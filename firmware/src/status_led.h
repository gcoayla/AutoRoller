// AutoRoller — abstracción del LED de estado (IStatusLed)
// Backends soportados (selección en hardware_profiles.h):
//   - LED_TYPE_WS2812   (FastLED, throttled ~30Hz + dirty-checked)
//   - LED_TYPE_SINGLE   (LED GPIO estándar / onboard con LEDC PWM)
//   - LED_TYPE_RGB_PWM  (LED RGB 3 pines con LEDC PWM)
//   - LED_TYPE_NONE     (sin LED)

#pragma once

#include <Arduino.h>

namespace ui {

class IStatusLed {
public:
    virtual ~IStatusLed() = default;
    virtual void begin(uint8_t brightness) = 0;
    virtual void setBrightness(uint8_t brightness) = 0;
    virtual void setColor(uint8_t r, uint8_t g, uint8_t b) = 0;
    virtual void flush(uint32_t nowMs) = 0;
    virtual const char* ledName() const = 0;
};

IStatusLed* createDefaultLed();

}  // namespace ui
