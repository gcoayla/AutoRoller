#include "motor_controller.h"

#include <algorithm>
#include <atomic>

#include <esp_task_wdt.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "config.h"
#include "motor_driver.h"
#include "storage.h"
#include "validation.h"

namespace motor {

enum class CmdType : uint8_t {
    MOVE_STEPS,
    MOVE_PCT,
    STOP,
    CALIBRATE,
    SET_HERE,
    SET_MAX_HERE,
    RELOAD,
};

struct MotorCmd {
    CmdType type;
    int32_t value;
};

struct MotorParams {
    bool     invert_direction = DEFAULT_INVERT_DIRECTION;
    bool     hold_torque      = false;
    uint32_t max_speed_hz     = DEFAULT_MAX_SPEED_HZ;
    uint32_t accel_hz_per_s   = DEFAULT_ACCEL_HZ_PER_S;
    bool     use_endstops     = DEFAULT_USE_ENDSTOPS;
    uint8_t  limit_open       = 0;
    uint8_t  limit_close      = 100;
};

static IMotorDriver*          s_driver       = nullptr;
static QueueHandle_t          s_cmdQueue     = nullptr;
static portMUX_TYPE           s_paramMux     = portMUX_INITIALIZER_UNLOCKED;
static MotorParams            s_pendingParams{};
static MotorParams            s_params{};

// Estado observable thread-safe desde red/UI/BLE/MQTT.
static std::atomic<uint8_t>   s_state{static_cast<uint8_t>(State::IDLE)};
static std::atomic<int32_t>   s_curPos{0};
static std::atomic<int32_t>   s_maxPos{DEFAULT_MAX_POSITION_STEPS};
static std::atomic<bool>      s_calibrated{false};
static std::atomic<bool>      s_abortCal{false};

static int32_t                s_lastSavedPos = 0;
static uint32_t               s_lastSaveMs   = 0;
static uint32_t               s_motionStartMs = 0;
static bool                   s_wasMoving    = false;

// Estado de anti-rebote para finales de carrera.
struct DebouncedInput {
    bool     stable     = false;
    bool     lastRaw    = false;
    uint32_t changedMs  = 0;
};
static DebouncedInput s_topSw;
static DebouncedInput s_botSw;
static DebouncedInput s_stallSw;

static constexpr uint32_t CAL_TIMEOUT_MS       = 90000UL;
static constexpr int32_t  CAL_MIN_VALID_STEPS  = 100;
static constexpr int32_t  CAL_MIN_MAX_STEPS    = 200000;
static constexpr uint32_t POS_SAVE_INTERVAL_MS = 15000UL;

// ---- helpers ---------------------------------------------------------------

static void setState(State st) {
    s_state.store(static_cast<uint8_t>(st));
}

static bool readRawEndstop(int pin) {
    if (pin < 0) return false;
    int v = digitalRead(pin);
    return ENDSTOP_ACTIVE_LOW ? (v == LOW) : (v == HIGH);
}

static bool updateDebounced(DebouncedInput& d, bool raw, uint32_t nowMs) {
    if (raw != d.lastRaw) {
        d.lastRaw   = raw;
        d.changedMs = nowMs;
    }
    if ((nowMs - d.changedMs) >= ENDSTOP_DEBOUNCE_MS) {
        d.stable = raw;
    }
    return d.stable;
}

static void resetDebouncedInputs(uint32_t nowMs) {
    s_topSw.stable      = false;
    s_topSw.lastRaw     = false;
    s_topSw.changedMs   = nowMs;
    s_botSw.stable      = false;
    s_botSw.lastRaw     = false;
    s_botSw.changedMs   = nowMs;
    s_stallSw.stable    = false;
    s_stallSw.lastRaw   = false;
    s_stallSw.changedMs = nowMs;
}

static bool endstopTopActive(uint32_t nowMs) {
    return updateDebounced(s_topSw, readRawEndstop(PIN_ENDSTOP_TOP), nowMs);
}

static bool endstopBottomActive(uint32_t nowMs) {
    return updateDebounced(s_botSw, readRawEndstop(PIN_ENDSTOP_BOTTOM), nowMs);
}

static bool stallActive(uint32_t nowMs) {
    if (!s_driver || !s_driver->supportsStallGuard()) return false;
    return updateDebounced(s_stallSw, s_driver->stallDetected(), nowMs);
}

static void enqueueCmd(const MotorCmd& cmd, bool front = false) {
    if (!s_cmdQueue) return;
    if (front) {
        if (xQueueSendToFront(s_cmdQueue, &cmd, 0) != pdTRUE) {
            MotorCmd dummy;
            xQueueReceive(s_cmdQueue, &dummy, 0);
            xQueueSendToFront(s_cmdQueue, &cmd, 0);
        }
    } else {
        if (xQueueSend(s_cmdQueue, &cmd, 0) != pdTRUE) {
            Serial.println("[MOTOR] WARN: cola de comandos llena");
        }
    }
}

static void persistPosIfChanged(int32_t cur, uint32_t nowMs, bool force) {
    if (cur == s_lastSavedPos) return;
    if (!force && (nowMs - s_lastSaveMs) < POS_SAVE_INTERVAL_MS) return;
    s_lastSaveMs = nowMs;
    if (storage::savePosition(cur)) {
        s_lastSavedPos = cur;
    }
}

static void applyMoveToSteps(int32_t steps) {
    if (!s_driver) return;
    int32_t maxP = s_maxPos.load();
    if (steps < 0) steps = 0;
    if (steps > maxP) steps = maxP;

    int32_t cur = s_driver->getCurrentPosition();
    if (steps == cur) {
        s_driver->stopMove();
        setState(State::IDLE);
        return;
    }
    s_driver->moveTo(steps);
    uint32_t nowMs = millis();
    resetDebouncedInputs(nowMs);
    s_motionStartMs = nowMs;
    s_wasMoving = true;
    setState((steps > cur) ? State::MOVING_DOWN : State::MOVING_UP);
}

static void applyMoveToPercent(uint8_t percent) {
    uint8_t clamped = validation::clampPercentToLimits(
        percent, s_params.limit_open, s_params.limit_close);
    int32_t maxP = s_maxPos.load();
    int32_t target = static_cast<int32_t>(
        (static_cast<int64_t>(clamped) * maxP + 50) / 100);
    applyMoveToSteps(target);
}

static void applyReload() {
    MotorParams np;
    portENTER_CRITICAL(&s_paramMux);
    np = s_pendingParams;
    portEXIT_CRITICAL(&s_paramMux);
    s_params = np;

    if (!s_driver) return;
    storage::Settings tmp;
    tmp.invert_direction = np.invert_direction;
    tmp.hold_torque      = np.hold_torque;
    tmp.max_speed_hz     = np.max_speed_hz;
    tmp.accel_hz_per_s   = np.accel_hz_per_s;
    tmp.use_endstops     = np.use_endstops;
    tmp.limit_open       = np.limit_open;
    tmp.limit_close      = np.limit_close;
    s_driver->reloadSettings(tmp);
}

static void applySetHere(int32_t value) {
    if (!s_driver) return;
    s_driver->forceStopAndNewPosition(value);
    s_curPos.store(value);
    s_lastSavedPos = value;
    s_lastSaveMs   = millis();
    s_wasMoving    = false;
    setState(State::IDLE);
    storage::savePosition(value);
}

static void applySetMaxHere() {
    if (!s_driver) return;
    s_driver->stopMove();
    int32_t pos = s_driver->getCurrentPosition();
    if (pos < CAL_MIN_VALID_STEPS) {
        Serial.printf("[MOTOR] setMaxHere rechazado: pos=%d < %d\n",
                      (int)pos, (int)CAL_MIN_VALID_STEPS);
        setState(State::IDLE);
        return;
    }
    s_maxPos.store(pos);
    s_curPos.store(pos);
    s_calibrated.store(true);
    s_lastSavedPos = pos;
    s_lastSaveMs   = millis();
    s_wasMoving    = false;
    setState(State::IDLE);
    storage::saveCalibration(pos, pos, true);
    Serial.printf("[MOTOR] calibración manual: max=%d\n", (int)pos);
}

// ---- calibración bloqueante (con timeout y abort) --------------------------

static void calibrateBlocking() {
    if (!s_driver) return;
    s_abortCal.store(false);
    setState(State::CALIBRATING);

    const uint32_t fastSpeed = s_params.max_speed_hz > 0
        ? s_params.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
    const uint32_t homeSpeed = std::min<uint32_t>(DEFAULT_HOMING_SPEED_HZ, fastSpeed);
    const uint32_t accel     = s_params.accel_hz_per_s > 0
        ? s_params.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;
    const int32_t  maxCalSteps = std::max<int32_t>(s_maxPos.load() * 4, CAL_MIN_MAX_STEPS);

    const bool hasSwitches = s_params.use_endstops &&
                             (PIN_ENDSTOP_TOP >= 0 && PIN_ENDSTOP_BOTTOM >= 0) &&
                             (strcmp(HW_ENDSTOPS_NAME, "stallguard") != 0);
    const bool hasStall    = s_params.use_endstops &&
                             s_driver->supportsStallGuard() &&
                             (strcmp(HW_ENDSTOPS_NAME, "stallguard") == 0);

    if (!hasSwitches && !hasStall) {
        Serial.println("[MOTOR] sin endstops/StallGuard: usa calibración manual (0 / máx aquí)");
        setState(State::IDLE);
        return;
    }

    auto restoreSpeed = [&]() {
        s_driver->setSpeedAndAccel(fastSpeed, accel);
    };

    const uint32_t tStart = millis();
    auto timedOut = [&]() -> bool {
        return (millis() - tStart) >= CAL_TIMEOUT_MS;
    };

    auto checkStopCondition = [&](bool isTop, int32_t startPos, uint32_t phaseStartMs) -> int {
        // 0 = continuar, 1 = tope detectado, -1 = abortado, -2 = timeout
        if (s_abortCal.load()) return -1;
        if (timedOut()) return -2;
        int32_t moved = std::abs(s_driver->getCurrentPosition() - startPos);
        if (moved > maxCalSteps) return -2;

        uint32_t now = millis();
        if (hasStall) {
            if ((now - phaseStartMs) >= STALLGUARD_BLANKING_MS && stallActive(now)) {
                return 1;
            }
        } else {
            if (isTop ? endstopTopActive(now) : endstopBottomActive(now)) {
                return 1;
            }
        }
        return 0;
    };

    // 1) Subir hasta tope superior (= 0)
    Serial.println("[MOTOR] calibrando: buscando tope superior...");
    s_driver->setSpeedAndAccel(homeSpeed, accel);
    int32_t p0 = s_driver->getCurrentPosition();
    uint32_t phaseStart = millis();
    resetDebouncedInputs(phaseStart);
    s_driver->runContinuous(-1);

    for (;;) {
        s_driver->tick();
        s_curPos.store(s_driver->getCurrentPosition());
        int r = checkStopCondition(true, p0, phaseStart);
        if (r == 1) break;
        if (r == -1) {
            s_driver->stopMove();
            restoreSpeed();
            setState(State::IDLE);
            Serial.println("[MOTOR] calibración abortada");
            return;
        }
        if (r == -2) {
            s_driver->stopMove();
            restoreSpeed();
            setState(State::FAULT);
            Serial.println("[MOTOR] ERROR: timeout buscando tope superior");
            return;
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    s_driver->forceStopAndNewPosition(0);
    s_curPos.store(0);

    // Pequeño retroceso para liberar el endstop/stall.
    s_driver->moveTo(50);
    phaseStart = millis();
    while (s_driver->isRunning()) {
        s_driver->tick();
        if (s_abortCal.load()) {
            s_driver->stopMove();
            restoreSpeed();
            setState(State::IDLE);
            return;
        }
        if (timedOut() || (millis() - phaseStart) > 5000UL) {
            s_driver->stopMove();
            restoreSpeed();
            setState(State::FAULT);
            return;
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    s_driver->setCurrentPosition(0);
    s_curPos.store(0);

    // 2) Bajar hasta tope inferior (= max_position)
    Serial.println("[MOTOR] calibrando: buscando tope inferior...");
    s_driver->setSpeedAndAccel(fastSpeed, accel);
    p0 = 0;
    phaseStart = millis();
    resetDebouncedInputs(phaseStart);
    s_driver->runContinuous(+1);

    for (;;) {
        s_driver->tick();
        s_curPos.store(s_driver->getCurrentPosition());
        int r = checkStopCondition(false, p0, phaseStart);
        if (r == 1) break;
        if (r == -1) {
            s_driver->stopMove();
            restoreSpeed();
            setState(State::IDLE);
            Serial.println("[MOTOR] calibración abortada");
            return;
        }
        if (r == -2) {
            s_driver->stopMove();
            restoreSpeed();
            setState(State::FAULT);
            Serial.println("[MOTOR] ERROR: timeout buscando tope inferior");
            return;
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(2));
    }

    int32_t maxP = s_driver->getCurrentPosition();
    s_driver->forceStopAndNewPosition(maxP);
    if (maxP < CAL_MIN_VALID_STEPS) {
        restoreSpeed();
        setState(State::FAULT);
        Serial.printf("[MOTOR] ERROR: recorrido calibrado inválido (%d)\n", (int)maxP);
        return;
    }

    s_maxPos.store(maxP);
    s_curPos.store(maxP);
    s_calibrated.store(true);
    s_lastSavedPos = maxP;
    s_lastSaveMs   = millis();
    storage::saveCalibration(maxP, maxP, true);
    Serial.printf("[MOTOR] calibrado: max=%d pasos\n", (int)maxP);

    // 3) Volver a 0 (totalmente arriba)
    restoreSpeed();
    s_driver->moveTo(0);
    while (s_driver->isRunning()) {
        s_driver->tick();
        s_curPos.store(s_driver->getCurrentPosition());
        if (s_abortCal.load() || timedOut()) {
            s_driver->stopMove();
            break;
        }
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    int32_t finalPos = s_driver->getCurrentPosition();
    s_curPos.store(finalPos);
    persistPosIfChanged(finalPos, millis(), true);
    setState(State::IDLE);
}

// ---- API pública -----------------------------------------------------------

void begin(const storage::Settings& s) {
    if (!s_cmdQueue) s_cmdQueue = xQueueCreate(16, sizeof(MotorCmd));

    int32_t maxP = s.max_position >= CAL_MIN_VALID_STEPS
        ? s.max_position : DEFAULT_MAX_POSITION_STEPS;
    int32_t curP = s.current_position;
    if (curP < 0) curP = 0;
    if (curP > maxP) curP = maxP;

    s_maxPos.store(maxP);
    s_curPos.store(curP);
    s_calibrated.store(s.calibrated);
    s_lastSavedPos = curP;
    s_lastSaveMs   = millis();

    s_params.invert_direction = s.invert_direction;
    s_params.hold_torque      = s.hold_torque;
    s_params.max_speed_hz     = s.max_speed_hz > 0 ? s.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
    s_params.accel_hz_per_s   = s.accel_hz_per_s > 0 ? s.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;
    s_params.use_endstops     = s.use_endstops;
    auto lim = validation::clampLimits(s.limit_open, s.limit_close);
    s_params.limit_open       = lim.open;
    s_params.limit_close      = lim.close;
    s_pendingParams           = s_params;

    // Configurar pines de finales de carrera con guard para GPIOs 34-39 en ESP32 clásico.
    auto pickInputMode = [](int pin) -> int {
        if (!ENDSTOP_ACTIVE_LOW) return INPUT;
#if defined(CONFIG_IDF_TARGET_ESP32)
        if (pin >= 34 && pin <= 39) return INPUT;  // input-only, sin pull-up interno
#endif
        return INPUT_PULLUP;
    };
    if (PIN_ENDSTOP_TOP >= 0)    pinMode(PIN_ENDSTOP_TOP,    pickInputMode(PIN_ENDSTOP_TOP));
    if (PIN_ENDSTOP_BOTTOM >= 0) pinMode(PIN_ENDSTOP_BOTTOM, pickInputMode(PIN_ENDSTOP_BOTTOM));

    s_driver = createDefaultDriver();
    storage::Settings bootCfg = s;
    bootCfg.current_position = curP;
    bootCfg.max_position     = maxP;
    bootCfg.max_speed_hz     = s_params.max_speed_hz;
    bootCfg.accel_hz_per_s   = s_params.accel_hz_per_s;

    if (!s_driver || !s_driver->begin(bootCfg)) {
        Serial.println("[MOTOR] ERROR: fallo al inicializar driver");
        setState(State::FAULT);
        return;
    }

    Serial.printf("[MOTOR] OK · driver=%s · pos=%d · max=%d · calib=%d · hold=%d\n",
                  s_driver->driverName(), (int)curP, (int)maxP,
                  (int)s.calibrated, (int)s.hold_torque);
}

void reloadFromSettings(const storage::Settings& s) {
    MotorParams np;
    np.invert_direction = s.invert_direction;
    np.hold_torque      = s.hold_torque;
    np.max_speed_hz     = s.max_speed_hz > 0 ? s.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
    np.accel_hz_per_s   = s.accel_hz_per_s > 0 ? s.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;
    np.use_endstops     = s.use_endstops;
    auto lim = validation::clampLimits(s.limit_open, s.limit_close);
    np.limit_open       = lim.open;
    np.limit_close      = lim.close;

    portENTER_CRITICAL(&s_paramMux);
    s_pendingParams = np;
    portEXIT_CRITICAL(&s_paramMux);
    enqueueCmd(MotorCmd{CmdType::RELOAD, 0});
}

void moveToSteps(int32_t steps) {
    enqueueCmd(MotorCmd{CmdType::MOVE_STEPS, steps});
}

void moveToPercent(uint8_t percent) {
    if (percent > 100) percent = 100;
    enqueueCmd(MotorCmd{CmdType::MOVE_PCT, static_cast<int32_t>(percent)});
}

void jogUp()   { moveToPercent(0); }
void jogDown() { moveToPercent(100); }

void stop() {
    s_abortCal.store(true);
    enqueueCmd(MotorCmd{CmdType::STOP, 0}, /*front=*/true);
}

void calibrate() {
    s_abortCal.store(false);
    enqueueCmd(MotorCmd{CmdType::CALIBRATE, 0});
}

void setZeroHere() {
    s_abortCal.store(true);
    enqueueCmd(MotorCmd{CmdType::SET_HERE, 0}, /*front=*/true);
}

bool setMaxHere() {
    int32_t pos = s_curPos.load();
    if (pos < CAL_MIN_VALID_STEPS) return false;
    s_abortCal.store(true);
    enqueueCmd(MotorCmd{CmdType::SET_MAX_HERE, 0}, /*front=*/true);
    return true;
}

void setHere(int32_t value) {
    s_abortCal.store(true);
    enqueueCmd(MotorCmd{CmdType::SET_HERE, value}, /*front=*/true);
}

State state()             { return static_cast<State>(s_state.load()); }
int32_t position()        { return s_curPos.load(); }
int32_t maxPosition()     { return s_maxPos.load(); }
bool isCalibrated()       { return s_calibrated.load(); }
const char* driverName()  { return s_driver ? s_driver->driverName() : HW_DRIVER_NAME; }

uint8_t positionPercent() {
    int32_t maxP = s_maxPos.load();
    if (maxP <= 0) return 0;
    int32_t p = s_curPos.load();
    if (p < 0) p = 0;
    if (p > maxP) p = maxP;
    return static_cast<uint8_t>((static_cast<int64_t>(p) * 100 + maxP / 2) / maxP);
}

// ---- bucle principal de motor (solo Core MOTOR_TASK_CORE) ------------------

static void processCommands() {
    if (!s_cmdQueue) return;
    MotorCmd cmd;
    while (xQueueReceive(s_cmdQueue, &cmd, 0) == pdTRUE) {
        switch (cmd.type) {
            case CmdType::RELOAD:
                applyReload();
                break;
            case CmdType::STOP:
                s_abortCal.store(true);
                if (s_driver) s_driver->stopMove();
                setState(State::IDLE);
                break;
            case CmdType::SET_HERE:
                applySetHere(cmd.value);
                break;
            case CmdType::SET_MAX_HERE:
                applySetMaxHere();
                break;
            case CmdType::MOVE_STEPS:
                applyMoveToSteps(cmd.value);
                break;
            case CmdType::MOVE_PCT:
                applyMoveToPercent(static_cast<uint8_t>(std::min<int32_t>(100, std::max<int32_t>(0, cmd.value))));
                break;
            case CmdType::CALIBRATE:
                calibrateBlocking();
                break;
        }
    }
}

void tick() {
    if (!s_driver) return;

    processCommands();
    s_driver->tick();

    const uint32_t nowMs = millis();
    State st = static_cast<State>(s_state.load());

    // Protección por finales de carrera / StallGuard (debounced y por dirección).
    if (s_params.use_endstops && (st == State::MOVING_UP || st == State::MOVING_DOWN)) {
        const bool checkStall = s_driver->supportsStallGuard() &&
                                (strcmp(HW_ENDSTOPS_NAME, "stallguard") == 0) &&
                                ((nowMs - s_motionStartMs) >= STALLGUARD_BLANKING_MS);
        if (st == State::MOVING_UP) {
            if (checkStall && stallActive(nowMs)) {
                s_driver->forceStopAndNewPosition(0);
                setState(State::IDLE);
            } else if (!checkStall && endstopTopActive(nowMs) &&
                       strcmp(HW_ENDSTOPS_NAME, "stallguard") != 0) {
                s_driver->forceStopAndNewPosition(0);
                setState(State::IDLE);
            }
        } else if (st == State::MOVING_DOWN) {
            int32_t maxP = s_maxPos.load();
            if (checkStall && stallActive(nowMs)) {
                s_driver->forceStopAndNewPosition(maxP);
                setState(State::IDLE);
            } else if (!checkStall && endstopBottomActive(nowMs) &&
                       strcmp(HW_ENDSTOPS_NAME, "stallguard") != 0) {
                s_driver->forceStopAndNewPosition(maxP);
                setState(State::IDLE);
            }
        }
    }

    st = static_cast<State>(s_state.load());
    bool running = s_driver->isRunning();
    if ((st == State::MOVING_UP || st == State::MOVING_DOWN) && !running) {
        setState(State::IDLE);
        st = State::IDLE;
    }

    int32_t cur = s_driver->getCurrentPosition();
    s_curPos.store(cur);

    // Guardar en NVS al detenerse (transición moviéndose -> idle) o cada 15 s.
    bool justStopped = s_wasMoving && !running;
    s_wasMoving = running;
    persistPosIfChanged(cur, nowMs, justStopped);
}

void task(void* arg) {
    (void)arg;
    esp_task_wdt_add(NULL);
    for (;;) {
        tick();
        esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

}  // namespace motor
