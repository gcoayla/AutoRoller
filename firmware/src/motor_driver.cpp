#include "motor_driver.h"

#include <algorithm>
#include <atomic>
#include <cmath>

#include "config.h"

#if __has_include(<esp_arduino_version.h>)
  #include <esp_arduino_version.h>
#endif

#if MOTOR_IS_STEPDIR
  #include <FastAccelStepper.h>
#endif

namespace motor {

// =============================================================================
//  Backend 1: STEP/DIR (TMC2209, TMC2208, A4988, DRV8825) via FastAccelStepper
// =============================================================================
#if MOTOR_IS_STEPDIR

class StepDirDriver final : public IMotorDriver {
public:
    bool begin(const storage::Settings& s) override {
        m_invert     = s.invert_direction;
        m_holdTorque = s.hold_torque;
        m_speedHz    = s.max_speed_hz > 0 ? s.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
        m_accel      = s.accel_hz_per_s > 0 ? s.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;

        configureMicrostepping();
        configureDiagPin();

        if (PIN_EN >= 0) {
            pinMode(PIN_EN, OUTPUT);
            digitalWrite(PIN_EN, EN_ACTIVE_LOW ? HIGH : LOW);  // deshabilitado al arrancar
        }

        m_engine.init();
        m_stepper = m_engine.stepperConnectToPin(PIN_STEP);
        if (!m_stepper) {
            Serial.printf("[MOTOR] ERROR: no se pudo asignar PIN_STEP=%d\n", PIN_STEP);
            return false;
        }
        if (PIN_DIR >= 0) {
            m_stepper->setDirectionPin(PIN_DIR, m_invert);
        }
        if (PIN_EN >= 0) {
            m_stepper->setEnablePin(PIN_EN, EN_ACTIVE_LOW);
            m_stepper->setAutoEnable(!m_holdTorque);
            if (m_holdTorque) m_stepper->enableOutputs();
        }
        m_stepper->setSpeedInHz(m_speedHz);
        m_stepper->setAcceleration(m_accel);
        m_stepper->setCurrentPosition(s.current_position);
        return true;
    }

    void reloadSettings(const storage::Settings& s) override {
        m_speedHz = s.max_speed_hz > 0 ? s.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
        m_accel   = s.accel_hz_per_s > 0 ? s.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;
        if (!m_stepper) return;

        m_stepper->setSpeedInHz(m_speedHz);
        m_stepper->setAcceleration(m_accel);

        if (s.invert_direction != m_invert) {
            m_invert = s.invert_direction;
            if (PIN_DIR >= 0 && !m_stepper->isRunning()) {
                m_stepper->setDirectionPin(PIN_DIR, m_invert);
            } else {
                m_pendingInvert = true;
            }
        }
        setHoldTorque(s.hold_torque);
    }

    void setSpeedAndAccel(uint32_t speedHz, uint32_t accelHzPerS) override {
        if (!m_stepper) return;
        if (speedHz > 0) m_stepper->setSpeedInHz(speedHz);
        if (accelHzPerS > 0) m_stepper->setAcceleration(accelHzPerS);
    }

    void moveTo(int32_t targetSteps) override {
        if (!m_stepper) return;
        applyPendingInvert();
        m_stepper->moveTo(targetSteps);
    }

    void runContinuous(int8_t dir) override {
        if (!m_stepper) return;
        applyPendingInvert();
        if (dir < 0)      m_stepper->runBackward();
        else if (dir > 0) m_stepper->runForward();
        else              m_stepper->stopMove();
    }

    void stopMove() override {
        if (m_stepper) m_stepper->stopMove();
    }

    void forceStopAndNewPosition(int32_t pos) override {
        if (m_stepper) m_stepper->forceStopAndNewPosition(pos);
    }

    void setCurrentPosition(int32_t pos) override {
        if (m_stepper) m_stepper->setCurrentPosition(pos);
    }

    int32_t getCurrentPosition() const override {
        return m_stepper ? m_stepper->getCurrentPosition() : 0;
    }

    bool isRunning() const override {
        return m_stepper ? m_stepper->isRunning() : false;
    }

    void setHoldTorque(bool hold) override {
        m_holdTorque = hold;
        if (!m_stepper || PIN_EN < 0) return;
        if (hold) {
            m_stepper->setAutoEnable(false);
            m_stepper->enableOutputs();
        } else {
            m_stepper->setAutoEnable(true);
            if (!m_stepper->isRunning()) {
                m_stepper->disableOutputs();
            }
        }
    }

    void tick() override {
        if (m_pendingInvert && m_stepper && !m_stepper->isRunning()) {
            applyPendingInvert();
        }
    }

    bool supportsStallGuard() const override {
        return HAS_STALLGUARD != 0;
    }

    bool stallDetected() const override {
#if HAS_STALLGUARD
        return digitalRead(PIN_DIAG) == HIGH;
#else
        return false;
#endif
    }

    const char* driverName() const override {
        return HW_DRIVER_NAME;
    }

private:
    static void configureMicrostepping() {
        auto setPin = [](int pin, int level) {
            if (pin < 0) return;
            pinMode(pin, OUTPUT);
            digitalWrite(pin, level);
        };
#if defined(MOTOR_DRIVER_A4988)
        // A4988 1/16 microstepping: MS1=H, MS2=H, MS3=H
        setPin(PIN_MS1, HIGH);
        setPin(PIN_MS2, HIGH);
        setPin(PIN_MS3, HIGH);
#elif defined(MOTOR_DRIVER_DRV8825)
        // DRV8825 1/16 microstepping: MS1=L, MS2=L, MS3=H (1/32 sería H,L,H)
        setPin(PIN_MS1, LOW);
        setPin(PIN_MS2, LOW);
        setPin(PIN_MS3, HIGH);
#else
        // TMC2209 / TMC2208 1/16 microstepping: MS1=H, MS2=H
        setPin(PIN_MS1, HIGH);
        setPin(PIN_MS2, HIGH);
#endif
    }

    static void configureDiagPin() {
#if HAS_STALLGUARD
  #if defined(CONFIG_IDF_TARGET_ESP32)
        if (PIN_DIAG >= 34 && PIN_DIAG <= 39) {
            pinMode(PIN_DIAG, INPUT);
            return;
        }
  #endif
        pinMode(PIN_DIAG, INPUT_PULLDOWN);
#endif
    }

    void applyPendingInvert() {
        if (!m_pendingInvert || !m_stepper || m_stepper->isRunning()) return;
        if (PIN_DIR >= 0) m_stepper->setDirectionPin(PIN_DIR, m_invert);
        m_pendingInvert = false;
    }

    FastAccelStepperEngine m_engine;
    FastAccelStepper*      m_stepper       = nullptr;
    bool                   m_invert        = false;
    bool                   m_pendingInvert = false;
    bool                   m_holdTorque    = false;
    uint32_t               m_speedHz       = DEFAULT_MAX_SPEED_HZ;
    uint32_t               m_accel         = DEFAULT_ACCEL_HZ_PER_S;
};

IMotorDriver* createDefaultDriver() {
    static StepDirDriver s_driver;
    return &s_driver;
}

// =============================================================================
//  Backend 2: ULN2003 (28BYJ-48 5V/12V — 8 medios pasos, ~4076/vuelta)
// =============================================================================
#elif defined(MOTOR_DRIVER_ULN2003)

static constexpr uint8_t ULN_HALF_STEP_SEQ[8][4] = {
    {1, 0, 0, 0},
    {1, 1, 0, 0},
    {0, 1, 0, 0},
    {0, 1, 1, 0},
    {0, 0, 1, 0},
    {0, 0, 1, 1},
    {0, 0, 0, 1},
    {1, 0, 0, 1},
};

class Uln2003Driver final : public IMotorDriver {
public:
    bool begin(const storage::Settings& s) override {
        m_pins[0] = PIN_ULN_IN1;
        m_pins[1] = PIN_ULN_IN2;
        m_pins[2] = PIN_ULN_IN3;
        m_pins[3] = PIN_ULN_IN4;
        for (int p : m_pins) {
            if (p < 0) {
                Serial.println("[MOTOR] ERROR: pines ULN2003 inválidos");
                return false;
            }
            pinMode(p, OUTPUT);
            digitalWrite(p, LOW);
        }
        m_invert     = s.invert_direction;
        m_holdTorque = s.hold_torque;
        m_maxSpeedHz = s.max_speed_hz > 0 ? s.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
        m_accel      = s.accel_hz_per_s > 0 ? s.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;
        m_pos        = s.current_position;
        m_target     = s.current_position;
        m_phase      = static_cast<uint8_t>(((m_pos % 8) + 8) % 8);
        m_lastTickUs = micros();
        if (m_holdTorque) writePhase(m_phase);
        else              deenergize();
        return true;
    }

    void reloadSettings(const storage::Settings& s) override {
        m_invert     = s.invert_direction;
        m_maxSpeedHz = s.max_speed_hz > 0 ? s.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
        m_accel      = s.accel_hz_per_s > 0 ? s.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;
        setHoldTorque(s.hold_torque);
    }

    void setSpeedAndAccel(uint32_t speedHz, uint32_t accelHzPerS) override {
        if (speedHz > 0)     m_maxSpeedHz = std::min<uint32_t>(speedHz, 2000u);
        if (accelHzPerS > 0) m_accel = accelHzPerS;
    }

    void moveTo(int32_t targetSteps) override {
        m_continuous = false;
        m_target     = targetSteps;
        if (m_target == m_pos) {
            m_running = false;
            m_curSpeed = 0.0f;
            if (!m_holdTorque) deenergize();
            return;
        }
        m_dir        = (m_target > m_pos) ? 1 : -1;
        m_running    = true;
        m_lastTickUs = micros();
    }

    void runContinuous(int8_t dir) override {
        if (dir == 0) {
            stopMove();
            return;
        }
        m_continuous = true;
        m_dir        = (dir > 0) ? 1 : -1;
        m_running    = true;
        m_lastTickUs = micros();
    }

    void stopMove() override {
        m_running    = false;
        m_continuous = false;
        m_target     = m_pos;
        m_curSpeed   = 0.0f;
        m_stepAccum  = 0.0f;
        if (!m_holdTorque) deenergize();
    }

    void forceStopAndNewPosition(int32_t pos) override {
        stopMove();
        m_pos    = pos;
        m_target = pos;
    }

    void setCurrentPosition(int32_t pos) override {
        m_pos = pos;
        if (!m_running) m_target = pos;
    }

    int32_t getCurrentPosition() const override { return m_pos; }
    bool    isRunning() const override          { return m_running; }

    void setHoldTorque(bool hold) override {
        m_holdTorque = hold;
        if (!m_running) {
            if (hold) writePhase(m_phase);
            else      deenergize();
        }
    }

    void tick() override {
        uint32_t nowUs = micros();
        uint32_t dtUs  = nowUs - m_lastTickUs;
        m_lastTickUs   = nowUs;
        if (!m_running) return;
        if (dtUs > 100000u) dtUs = 100000u;  // evita saltos tras stall/delay

        const float dt = static_cast<float>(dtUs) * 1e-6f;
        const float maxSpd = static_cast<float>(std::min<uint32_t>(m_maxSpeedHz, 2000u));
        const float accel  = static_cast<float>(std::max<uint32_t>(m_accel, 100u));

        float desiredSpd = maxSpd;
        if (!m_continuous) {
            int32_t rem = (m_dir > 0) ? (m_target - m_pos) : (m_pos - m_target);
            if (rem <= 0) {
                stopMove();
                return;
            }
            // Velocidad máxima permitida para poder frenar en `rem` pasos.
            float brakeSpd = std::sqrt(2.0f * accel * static_cast<float>(rem));
            if (brakeSpd < desiredSpd) desiredSpd = brakeSpd;
            if (desiredSpd < 80.0f) desiredSpd = 80.0f;
        }

        if (m_curSpeed < desiredSpd) {
            m_curSpeed = std::min(desiredSpd, m_curSpeed + accel * dt);
        } else if (m_curSpeed > desiredSpd) {
            m_curSpeed = std::max(desiredSpd, m_curSpeed - accel * dt);
        }
        if (m_curSpeed < 60.0f) m_curSpeed = 60.0f;

        m_stepAccum += m_curSpeed * dt;
        // Limita a un pequeño lote por tick para mantener respuesta de stop/endstops.
        int maxBurst = 16;
        while (m_stepAccum >= 1.0f && maxBurst-- > 0) {
            m_stepAccum -= 1.0f;
            int8_t physDir = m_invert ? -m_dir : m_dir;
            m_phase = static_cast<uint8_t>((m_phase + (physDir > 0 ? 1 : 7)) & 7u);
            writePhase(m_phase);
            m_pos += m_dir;
            if (!m_continuous && m_pos == m_target) {
                stopMove();
                return;
            }
        }
    }

    const char* driverName() const override { return HW_DRIVER_NAME; }

private:
    void writePhase(uint8_t phase) {
        const uint8_t* row = ULN_HALF_STEP_SEQ[phase & 7u];
        for (int i = 0; i < 4; ++i) {
            digitalWrite(m_pins[i], row[i] ? HIGH : LOW);
        }
    }

    void deenergize() {
        for (int i = 0; i < 4; ++i) {
            digitalWrite(m_pins[i], LOW);
        }
    }

    int      m_pins[4]    = {-1, -1, -1, -1};
    bool     m_invert     = false;
    bool     m_holdTorque = false;
    bool     m_running    = false;
    bool     m_continuous = false;
    int8_t   m_dir        = 1;
    uint8_t  m_phase      = 0;
    uint32_t m_maxSpeedHz = DEFAULT_MAX_SPEED_HZ;
    uint32_t m_accel      = DEFAULT_ACCEL_HZ_PER_S;
    float    m_curSpeed   = 0.0f;
    float    m_stepAccum  = 0.0f;
    int32_t  m_pos        = 0;
    int32_t  m_target     = 0;
    uint32_t m_lastTickUs = 0;
};

IMotorDriver* createDefaultDriver() {
    static Uln2003Driver s_driver;
    return &s_driver;
}

// =============================================================================
//  Backend 3: DC H-Bridge (L298N / TB6612FNG / DRV8833)
// =============================================================================
#elif defined(MOTOR_DRIVER_DC_HBRIDGE)

#ifndef DC_PWM_FREQ_HZ
  #define DC_PWM_FREQ_HZ 20000
#endif
#ifndef DC_PWM_RES_BITS
  #define DC_PWM_RES_BITS 8
#endif
#ifndef DC_LEDC_CHANNEL
  #define DC_LEDC_CHANNEL 0
#endif
#ifndef DC_USE_ENCODER
  #define DC_USE_ENCODER 0
#endif

#if DC_USE_ENCODER
static portMUX_TYPE           s_encMux = portMUX_INITIALIZER_UNLOCKED;
static volatile int32_t       s_encPos = 0;
static volatile int8_t        s_encDir = 1;
static volatile bool          s_encInvert = false;

static void IRAM_ATTR onEncoderEdge() {
    int8_t d = s_encDir;
#if PIN_DC_ENC_B >= 0
    int a = digitalRead(PIN_DC_ENC_A);
    int b = digitalRead(PIN_DC_ENC_B);
    d = (a == b) ? 1 : -1;
#endif
    if (s_encInvert) d = -d;
    portENTER_CRITICAL_ISR(&s_encMux);
    s_encPos += d;
    portEXIT_CRITICAL_ISR(&s_encMux);
}
#endif

class DcHBridgeDriver final : public IMotorDriver {
public:
    bool begin(const storage::Settings& s) override {
        if (PIN_DC_IN1 < 0 || PIN_DC_IN2 < 0) {
            Serial.println("[MOTOR] ERROR: pines DC H-Bridge inválidos");
            return false;
        }
        pinMode(PIN_DC_IN1, OUTPUT);
        pinMode(PIN_DC_IN2, OUTPUT);
        digitalWrite(PIN_DC_IN1, LOW);
        digitalWrite(PIN_DC_IN2, LOW);

        if (PIN_DC_PWM >= 0) {
#if defined(ESP_ARDUINO_VERSION) && ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
            ledcAttach(PIN_DC_PWM, DC_PWM_FREQ_HZ, DC_PWM_RES_BITS);
#else
            ledcSetup(DC_LEDC_CHANNEL, DC_PWM_FREQ_HZ, DC_PWM_RES_BITS);
            ledcAttachPin(PIN_DC_PWM, DC_LEDC_CHANNEL);
#endif
            writePwm(0);
        }

        m_invert     = s.invert_direction;
        m_holdTorque = s.hold_torque;
        m_maxSpeedHz = s.max_speed_hz > 0 ? s.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
        m_accel      = s.accel_hz_per_s > 0 ? s.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;
        m_pos        = s.current_position;
        m_target     = s.current_position;
        m_lastTickUs = micros();

#if DC_USE_ENCODER && PIN_DC_ENC_A >= 0
        auto encMode = [](int pin) -> int {
  #if defined(CONFIG_IDF_TARGET_ESP32)
            if (pin >= 34 && pin <= 39) return INPUT;
  #endif
            return INPUT_PULLUP;
        };
        pinMode(PIN_DC_ENC_A, encMode(PIN_DC_ENC_A));
        if (PIN_DC_ENC_B >= 0) pinMode(PIN_DC_ENC_B, encMode(PIN_DC_ENC_B));
        s_encInvert = m_invert;
        portENTER_CRITICAL(&s_encMux);
        s_encPos = m_pos;
        portEXIT_CRITICAL(&s_encMux);
        attachInterrupt(digitalPinToInterrupt(PIN_DC_ENC_A), onEncoderEdge, CHANGE);
#endif
        return true;
    }

    void reloadSettings(const storage::Settings& s) override {
        m_invert     = s.invert_direction;
        m_maxSpeedHz = s.max_speed_hz > 0 ? s.max_speed_hz : DEFAULT_MAX_SPEED_HZ;
        m_accel      = s.accel_hz_per_s > 0 ? s.accel_hz_per_s : DEFAULT_ACCEL_HZ_PER_S;
        m_holdTorque = s.hold_torque;
#if DC_USE_ENCODER
        s_encInvert = m_invert;
#endif
    }

    void setSpeedAndAccel(uint32_t speedHz, uint32_t accelHzPerS) override {
        if (speedHz > 0)     m_maxSpeedHz = speedHz;
        if (accelHzPerS > 0) m_accel = accelHzPerS;
    }

    void moveTo(int32_t targetSteps) override {
        syncFromEncoder();
        m_continuous = false;
        m_target     = targetSteps;
        if (m_target == m_pos) {
            stopMove();
            return;
        }
        m_dir        = (m_target > m_pos) ? 1 : -1;
        m_running    = true;
        m_lastTickUs = micros();
    }

    void runContinuous(int8_t dir) override {
        if (dir == 0) {
            stopMove();
            return;
        }
        m_continuous = true;
        m_dir        = (dir > 0) ? 1 : -1;
        m_running    = true;
        m_lastTickUs = micros();
    }

    void stopMove() override {
        m_running    = false;
        m_continuous = false;
        m_curDuty    = 0.0f;
        m_virtAccum  = 0.0f;
        writePwm(0);
        if (m_holdTorque) {
            // Freno activo (cortocircuita devanado)
            digitalWrite(PIN_DC_IN1, HIGH);
            digitalWrite(PIN_DC_IN2, HIGH);
        } else {
            digitalWrite(PIN_DC_IN1, LOW);
            digitalWrite(PIN_DC_IN2, LOW);
        }
        syncFromEncoder();
        m_target = m_pos;
    }

    void forceStopAndNewPosition(int32_t pos) override {
        stopMove();
        setCurrentPosition(pos);
    }

    void setCurrentPosition(int32_t pos) override {
        m_pos = pos;
        if (!m_running) m_target = pos;
#if DC_USE_ENCODER
        portENTER_CRITICAL(&s_encMux);
        s_encPos = pos;
        portEXIT_CRITICAL(&s_encMux);
#endif
    }

    int32_t getCurrentPosition() const override {
#if DC_USE_ENCODER
        int32_t v;
        portENTER_CRITICAL(&s_encMux);
        v = s_encPos;
        portEXIT_CRITICAL(&s_encMux);
        return v;
#else
        return m_pos;
#endif
    }

    bool isRunning() const override { return m_running; }

    void setHoldTorque(bool hold) override {
        m_holdTorque = hold;
        if (!m_running) {
            digitalWrite(PIN_DC_IN1, hold ? HIGH : LOW);
            digitalWrite(PIN_DC_IN2, hold ? HIGH : LOW);
        }
    }

    void tick() override {
        uint32_t nowUs = micros();
        uint32_t dtUs  = nowUs - m_lastTickUs;
        m_lastTickUs   = nowUs;
        if (!m_running) return;
        if (dtUs > 100000u) dtUs = 100000u;

        syncFromEncoder();
        const float dt = static_cast<float>(dtUs) * 1e-6f;

        if (!m_continuous) {
            int32_t rem = (m_dir > 0) ? (m_target - m_pos) : (m_pos - m_target);
            if (rem <= 0) {
                stopMove();
                return;
            }
        }

        // Rampa PWM (0..255) proporcional a accel/max_speed.
        const float rampRate = (255.0f * static_cast<float>(std::max<uint32_t>(m_accel, 100u))) /
                               static_cast<float>(std::max<uint32_t>(m_maxSpeedHz, 100u));
        float targetDuty = 255.0f;
        if (!m_continuous) {
            int32_t rem = std::abs(m_target - m_pos);
            if (rem < 200) {
                targetDuty = std::max(110.0f, 255.0f * (static_cast<float>(rem) / 200.0f));
            }
        }
        if (m_curDuty < targetDuty) m_curDuty = std::min(targetDuty, m_curDuty + rampRate * dt);
        else                        m_curDuty = std::max(targetDuty, m_curDuty - rampRate * dt);

        int8_t physDir = m_invert ? -m_dir : m_dir;
#if DC_USE_ENCODER
        s_encDir = m_dir;
#endif
        digitalWrite(PIN_DC_IN1, physDir > 0 ? HIGH : LOW);
        digitalWrite(PIN_DC_IN2, physDir > 0 ? LOW  : HIGH);
        writePwm(static_cast<uint32_t>(m_curDuty));

#if !DC_USE_ENCODER
        // Estimación virtual de posición proporcional al ciclo útil PWM.
        float estHz = static_cast<float>(m_maxSpeedHz) * (m_curDuty / 255.0f);
        m_virtAccum += estHz * dt;
        int32_t delta = static_cast<int32_t>(m_virtAccum);
        if (delta > 0) {
            m_virtAccum -= static_cast<float>(delta);
            m_pos += m_dir * delta;
            if (!m_continuous &&
                ((m_dir > 0 && m_pos >= m_target) || (m_dir < 0 && m_pos <= m_target))) {
                m_pos = m_target;
                stopMove();
            }
        }
#endif
    }

    const char* driverName() const override { return HW_DRIVER_NAME; }

private:
    static void writePwm(uint32_t duty) {
        if (PIN_DC_PWM < 0) return;
        if (duty > 255u) duty = 255u;
#if defined(ESP_ARDUINO_VERSION) && ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
        ledcWrite(PIN_DC_PWM, duty);
#else
        ledcWrite(DC_LEDC_CHANNEL, duty);
#endif
    }

    void syncFromEncoder() {
#if DC_USE_ENCODER
        portENTER_CRITICAL(&s_encMux);
        m_pos = s_encPos;
        portEXIT_CRITICAL(&s_encMux);
#endif
    }

    bool     m_invert     = false;
    bool     m_holdTorque = false;
    bool     m_running    = false;
    bool     m_continuous = false;
    int8_t   m_dir        = 1;
    uint32_t m_maxSpeedHz = DEFAULT_MAX_SPEED_HZ;
    uint32_t m_accel      = DEFAULT_ACCEL_HZ_PER_S;
    float    m_curDuty    = 0.0f;
    float    m_virtAccum  = 0.0f;
    int32_t  m_pos        = 0;
    int32_t  m_target     = 0;
    uint32_t m_lastTickUs = 0;
};

IMotorDriver* createDefaultDriver() {
    static DcHBridgeDriver s_driver;
    return &s_driver;
}

#endif

}  // namespace motor
