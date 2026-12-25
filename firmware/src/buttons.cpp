#include "buttons.h"

#include <atomic>
#include <cmath>

#include <Arduino.h>

#include "ble_provisioning.h"
#include "config.h"
#include "motor_controller.h"
#include "status_led.h"
#include "wifi_manager.h"

namespace ui {

static IStatusLed*          s_led = nullptr;
static std::atomic<uint8_t> s_ledBrightness{DEFAULT_LED_BRIGHTNESS};

struct Btn {
    int      pin;
    bool     active_low;
    bool     last        = false;
    bool     lastRaw     = false;
    uint32_t lastChange  = 0;
    uint32_t pressedAt   = 0;
    bool     longHandled = false;
    bool     bootIgnored = false;

    Btn(int p, bool al) : pin(p), active_low(al) {}
};

static Btn s_up(PIN_BUTTON_UP,   BUTTON_ACTIVE_LOW != 0);
static Btn s_dn(PIN_BUTTON_DOWN, BUTTON_ACTIVE_LOW != 0);
static Btn s_st(PIN_BUTTON_STOP, BUTTON_ACTIVE_LOW != 0);

static bool s_singleNextDown = false;

static bool readBtnRaw(const Btn& b) {
    if (b.pin < 0) return false;
    int v = digitalRead(b.pin);
    return b.active_low ? (v == LOW) : (v == HIGH);
}

static void setupBtnPin(Btn& b) {
    if (b.pin < 0) return;
    int mode = INPUT;
    if (b.active_low) {
#if defined(CONFIG_IDF_TARGET_ESP32)
        mode = (b.pin >= 34 && b.pin <= 39) ? INPUT : INPUT_PULLUP;
#else
        mode = INPUT_PULLUP;
#endif
    }
    pinMode(b.pin, mode);
    bool pressed = readBtnRaw(b);
    b.last        = pressed;
    b.lastRaw     = pressed;
    b.bootIgnored = pressed;  // ignora botones mantenidos al arrancar
    b.longHandled = pressed;
    b.lastChange  = millis();
}

void begin(uint8_t ledBrightness) {
    s_ledBrightness.store(ledBrightness);

#if defined(BUTTON_MODE_3)
    setupBtnPin(s_up);
    setupBtnPin(s_dn);
    setupBtnPin(s_st);
#elif defined(BUTTON_MODE_1)
    setupBtnPin(s_up);
#elif defined(BUTTON_MODE_2)
    setupBtnPin(s_up);
    setupBtnPin(s_dn);
#endif

    s_led = createDefaultLed();
    if (s_led) s_led->begin(ledBrightness);
}

void setLedBrightness(uint8_t ledBrightness) {
    s_ledBrightness.store(ledBrightness);
}

static uint8_t pulseWave(uint32_t t, uint32_t div) {
    // Onda senoidal 0..255 sin depender de FastLED cuando LED_TYPE_WS2812 está off.
    float phase = static_cast<float>((t / div) & 0xFFu) * (6.2831853f / 256.0f);
    return static_cast<uint8_t>(127.5f + 127.5f * std::sin(phase));
}

static void updateLed() {
    if (!s_led) return;
    uint32_t t = millis();
    s_led->setBrightness(s_ledBrightness.load());

    uint8_t r = 0, g = 0, b = 0;

    if (bleprov::isConnected()) {
        // Cliente BLE conectado: cian fijo.
        r = 0; g = 32; b = 64;
    } else {
        switch (netcfg::mode()) {
            case netcfg::Mode::PORTAL:
                r = 0; g = 0; b = pulseWave(t, 5);
                break;
            case netcfg::Mode::CONNECTING: {
                uint8_t w = pulseWave(t, 5);
                r = w; g = w; b = 0;
                break;
            }
            case netcfg::Mode::CONNECTED:
                switch (motor::state()) {
                    case motor::State::IDLE:        r = 0;  g = 32; b = 0;  break;
                    case motor::State::MOVING_UP:
                    case motor::State::MOVING_DOWN: r = 0;  g = pulseWave(t, 3); b = 0; break;
                    case motor::State::CALIBRATING: r = 64; g = 32; b = 0;  break;
                    case motor::State::FAULT:       r = 96; g = 0;  b = 0;  break;
                    default:                        r = 0;  g = 16; b = 16; break;
                }
                break;
            default:
                r = 16; g = 0; b = 16;
                break;
        }
    }
    s_led->setColor(r, g, b);
    s_led->flush(t);
}

static bool isMotorMoving() {
    motor::State st = motor::state();
    return st == motor::State::MOVING_UP ||
           st == motor::State::MOVING_DOWN ||
           st == motor::State::CALIBRATING ||
           st == motor::State::HOMING;
}

// Devuelve true en flanco de liberación corta (no long-press ni bootIgnored).
static bool pollBtn(Btn& b, uint32_t t, bool& shortReleased) {
    shortReleased = false;
    if (b.pin < 0) return false;
    bool raw = readBtnRaw(b);
    if (raw != b.lastRaw) {
        b.lastRaw    = raw;
        b.lastChange = t;
    }
    if (raw != b.last && (t - b.lastChange) >= BUTTON_DEBOUNCE_MS) {
        b.last = raw;
        if (raw) {
            b.pressedAt   = t;
            b.longHandled = false;
        } else {
            if (!b.bootIgnored && !b.longHandled) {
                shortReleased = true;
            }
            b.bootIgnored = false;
            b.longHandled = false;
        }
    }
    return b.last;
}

static void handleButtons() {
#if defined(BUTTON_MODE_NONE)
    return;
#elif defined(BUTTON_MODE_1)
    uint32_t t = millis();
    bool upRel = false;
    bool upNow = pollBtn(s_up, t, upRel);
    if (upRel) {
        if (isMotorMoving()) {
            motor::stop();
        } else if (s_singleNextDown) {
            motor::jogDown();
            s_singleNextDown = false;
        } else {
            motor::jogUp();
            s_singleNextDown = true;
        }
    }
    if (upNow && !s_up.bootIgnored && !s_up.longHandled &&
        (t - s_up.pressedAt) >= BUTTON_LONGPRESS_MS) {
        s_up.longHandled = true;
        Serial.println("[UI] Long-press 1-botón → reactivar BLE");
        bleprov::start();
    }
#else
    uint32_t t = millis();
    bool upRel = false, dnRel = false, stRel = false;
    bool upNow = pollBtn(s_up, t, upRel);
    bool dnNow = pollBtn(s_dn, t, dnRel);
  #if defined(BUTTON_MODE_3)
    pollBtn(s_st, t, stRel);
    if (stRel) motor::stop();
  #endif

    // Pulsación larga simultánea UP+DOWN >= 800ms -> forzar portal WiFi (sin doble disparo)
    if (upNow && dnNow && !s_up.bootIgnored && !s_dn.bootIgnored &&
        !s_up.longHandled && !s_dn.longHandled) {
        uint32_t bothSince = (s_up.pressedAt > s_dn.pressedAt) ? s_up.pressedAt : s_dn.pressedAt;
        if ((t - bothSince) >= BUTTON_LONGPRESS_MS) {
            s_up.longHandled = true;
            s_dn.longHandled = true;
            Serial.println("[UI] Long-press UP+DOWN → portal WiFi");
            netcfg::forcePortal();
        }
    } else if (upNow && !dnNow && !s_up.bootIgnored && !s_up.longHandled &&
               (t - s_up.pressedAt) >= BUTTON_LONGPRESS_MS) {
        s_up.longHandled = true;
        Serial.println("[UI] Long-press UP → reactivar BLE");
        bleprov::start();
    }

    // Pulsación corta en liberación: si está moviéndose detiene, si no arranca.
    if (upRel) {
        if (isMotorMoving()) motor::stop();
        else                 motor::jogUp();
    }
    if (dnRel) {
        if (isMotorMoving()) motor::stop();
        else                 motor::jogDown();
    }
#endif
}

void loop() {
    handleButtons();
    updateLed();
}

}  // namespace ui
