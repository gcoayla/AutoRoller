// AutoRoller — botones físicos y LED de estado.
// Maneja anti-rebote, modos 1/2/3/none y pulsaciones largas sin doble disparo.

#pragma once

#include <stdint.h>

namespace ui {

void begin(uint8_t ledBrightness);
void setLedBrightness(uint8_t ledBrightness);
void loop();

}  // namespace ui
