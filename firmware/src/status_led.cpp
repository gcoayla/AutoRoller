#include "status_led.h"

#include <algorithm>

#include "config.h"

#if __has_include(<esp_arduino_version.h>)
  #include <esp_arduino_version.h>
#endif

#if defined(LED_TYPE_WS2812)
  #include <FastLED.h>
#endif

namespace ui {

static constexpr uint32_t LED_MIN_REFRESH_MS = 33;  // ~30 Hz max

#if defined(LED_TYPE_SINGLE) || defined(LED_TYPE_RGB_PWM)
static void ledPwmAttach(int pin, int ch) {
    if (pin < 0) return;
#if defined(ESP_ARDUINO_VERSION) && ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
    (void)ch;
    ledcAttach(pin, 5000, 8);
#else
    ledcSetup(ch, 5000, 8);
    ledcAttachPin(pin, ch);
#endif
}

static void ledPwmWrite(int pin, int ch, uint8_t duty) {
    if (pin < 0) return;
#if defined(LED_TYPE_RGB_PWM) && defined(LED_RGB_ACTIVE_LOW)
    duty = 255u - duty;
#elif defined(LED_TYPE_SINGLE) && defined(LED_SINGLE_ACTIVE_LOW)
    duty = 255u - duty;
#endif
#if defined(ESP_ARDUINO_VERSION) && ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
    (void)ch;
    ledcWrite(pin, duty);
#else
    ledcWrite(ch, duty);
#endif
}
#endif

// =============================================================================
//  WS2812 (FastLED, throttled ~30 Hz + dirty check)
// =============================================================================
#if defined(LED_TYPE_WS2812)

class Ws2812Led final : public IStatusLed {
public:
    void begin(uint8_t brightness) override {
        m_brightness = brightness;
        if (PIN_LED_STATUS < 0) return;
        FastLED.addLeds<WS2812B, PIN_LED_STATUS, GRB>(m_leds, LED_COUNT);
        FastLED.setBrightness(m_brightness);
        for (int i = 0; i < LED_COUNT; ++i) m_leds[i] = CRGB::Black;
        FastLED.show();
        m_lastFlushMs = millis();
        m_lastR = m_lastG = m_lastB = 0;
        m_lastBri = m_brightness;
        m_dirty = false;
    }

    void setBrightness(uint8_t brightness) override {
        if (brightness != m_brightness) {
            m_brightness = brightness;
            m_dirty = true;
        }
    }

    void setColor(uint8_t r, uint8_t g, uint8_t b) override {
        if (r != m_r || g != m_g || b != m_b) {
            m_r = r; m_g = g; m_b = b;
            m_dirty = true;
        }
    }

    void flush(uint32_t nowMs) override {
        if (PIN_LED_STATUS < 0) return;
        if (!m_dirty &&
            m_r == m_lastR && m_g == m_lastG && m_b == m_lastB &&
            m_brightness == m_lastBri) {
            return;
        }
        if ((nowMs - m_lastFlushMs) < LED_MIN_REFRESH_MS) return;

        m_lastFlushMs = nowMs;
        m_lastR = m_r; m_lastG = m_g; m_lastB = m_b;
        m_lastBri = m_brightness;
        m_dirty = false;

        FastLED.setBrightness(m_brightness);
        CRGB col = (m_brightness == 0) ? CRGB::Black : CRGB(m_r, m_g, m_b);
        for (int i = 0; i < LED_COUNT; ++i) m_leds[i] = col;
        FastLED.show();
    }

    const char* ledName() const override { return HW_LED_NAME; }

private:
    CRGB     m_leds[LED_COUNT];
    uint8_t  m_r = 0, m_g = 0, m_b = 0;
    uint8_t  m_lastR = 0, m_lastG = 0, m_lastB = 0;
    uint8_t  m_brightness = DEFAULT_LED_BRIGHTNESS;
    uint8_t  m_lastBri = DEFAULT_LED_BRIGHTNESS;
    uint32_t m_lastFlushMs = 0;
    bool     m_dirty = true;
};

IStatusLed* createDefaultLed() {
    static Ws2812Led s_led;
    return &s_led;
}

// =============================================================================
//  LED único (LEDC PWM)
// =============================================================================
#elif defined(LED_TYPE_SINGLE)

static constexpr int LED_SINGLE_CH = 4;

class SinglePwmLed final : public IStatusLed {
public:
    void begin(uint8_t brightness) override {
        m_brightness = brightness;
        if (PIN_LED_STATUS < 0) return;
        ledPwmAttach(PIN_LED_STATUS, LED_SINGLE_CH);
        ledPwmWrite(PIN_LED_STATUS, LED_SINGLE_CH, 0);
        m_lastDuty = 0;
        m_lastFlushMs = millis();
    }

    void setBrightness(uint8_t brightness) override { m_brightness = brightness; }

    void setColor(uint8_t r, uint8_t g, uint8_t b) override {
        m_level = std::max(r, std::max(g, b));
    }

    void flush(uint32_t nowMs) override {
        if (PIN_LED_STATUS < 0) return;
        uint8_t duty = static_cast<uint8_t>((static_cast<uint16_t>(m_level) * m_brightness) / 255u);
        if (duty == m_lastDuty) return;
        if ((nowMs - m_lastFlushMs) < LED_MIN_REFRESH_MS) return;
        m_lastFlushMs = nowMs;
        m_lastDuty = duty;
        ledPwmWrite(PIN_LED_STATUS, LED_SINGLE_CH, duty);
    }

    const char* ledName() const override { return HW_LED_NAME; }

private:
    uint8_t  m_level = 0;
    uint8_t  m_brightness = DEFAULT_LED_BRIGHTNESS;
    uint8_t  m_lastDuty = 0;
    uint32_t m_lastFlushMs = 0;
};

IStatusLed* createDefaultLed() {
    static SinglePwmLed s_led;
    return &s_led;
}

// =============================================================================
//  LED RGB PWM 3 pines (LEDC)
// =============================================================================
#elif defined(LED_TYPE_RGB_PWM)

static constexpr int LED_R_CH = 4;
static constexpr int LED_G_CH = 5;
static constexpr int LED_B_CH = 6;

class RgbPwmLed final : public IStatusLed {
public:
    void begin(uint8_t brightness) override {
        m_brightness = brightness;
        ledPwmAttach(PIN_LED_R, LED_R_CH);
        ledPwmAttach(PIN_LED_G, LED_G_CH);
        ledPwmAttach(PIN_LED_B, LED_B_CH);
        ledPwmWrite(PIN_LED_R, LED_R_CH, 0);
        ledPwmWrite(PIN_LED_G, LED_G_CH, 0);
        ledPwmWrite(PIN_LED_B, LED_B_CH, 0);
        m_lastFlushMs = millis();
    }

    void setBrightness(uint8_t brightness) override { m_brightness = brightness; }

    void setColor(uint8_t r, uint8_t g, uint8_t b) override {
        m_r = r; m_g = g; m_b = b;
    }

    void flush(uint32_t nowMs) override {
        uint8_t sr = static_cast<uint8_t>((static_cast<uint16_t>(m_r) * m_brightness) / 255u);
        uint8_t sg = static_cast<uint8_t>((static_cast<uint16_t>(m_g) * m_brightness) / 255u);
        uint8_t sb = static_cast<uint8_t>((static_cast<uint16_t>(m_b) * m_brightness) / 255u);
        if (sr == m_lastR && sg == m_lastG && sb == m_lastB) return;
        if ((nowMs - m_lastFlushMs) < LED_MIN_REFRESH_MS) return;
        m_lastFlushMs = nowMs;
        m_lastR = sr; m_lastG = sg; m_lastB = sb;
        ledPwmWrite(PIN_LED_R, LED_R_CH, sr);
        ledPwmWrite(PIN_LED_G, LED_G_CH, sg);
        ledPwmWrite(PIN_LED_B, LED_B_CH, sb);
    }

    const char* ledName() const override { return HW_LED_NAME; }

private:
    uint8_t  m_r = 0, m_g = 0, m_b = 0;
    uint8_t  m_lastR = 0, m_lastG = 0, m_lastB = 0;
    uint8_t  m_brightness = DEFAULT_LED_BRIGHTNESS;
    uint32_t m_lastFlushMs = 0;
};

IStatusLed* createDefaultLed() {
    static RgbPwmLed s_led;
    return &s_led;
}

// =============================================================================
//  Headless (sin LED)
// =============================================================================
#else

class NoLed final : public IStatusLed {
public:
    void begin(uint8_t) override {}
    void setBrightness(uint8_t) override {}
    void setColor(uint8_t, uint8_t, uint8_t) override {}
    void flush(uint32_t) override {}
    const char* ledName() const override { return HW_LED_NAME; }
};

IStatusLed* createDefaultLed() {
    static NoLed s_led;
    return &s_led;
}

#endif

}  // namespace ui
