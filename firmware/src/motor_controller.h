// AutoRoller — control del motor con cola de comandos FreeRTOS
// Todas las operaciones sobre el IMotorDriver se ejecutan exclusivamente en
// `motor::task` para eliminar condiciones de carrera entre núcleos.

#pragma once

#include <Arduino.h>

#include "storage.h"

namespace motor {

enum class State : uint8_t {
    IDLE,
    MOVING_UP,
    MOVING_DOWN,
    HOMING,
    CALIBRATING,
    FAULT,
};

void begin(const storage::Settings& s);

// Re-aplica campos de Settings en runtime (cola FreeRTOS → motor::task).
void reloadFromSettings(const storage::Settings& s);

// Mover a porcentaje 0..100 (0 = totalmente arriba, 100 = totalmente abajo).
void moveToPercent(uint8_t percent);

// Mover a una posición concreta en pasos.
void moveToSteps(int32_t steps);

// Subir / bajar de forma libre (clamped a limit_open / limit_close).
void jogUp();
void jogDown();

// Detener inmediatamente (también aborta calibración en curso).
void stop();

// Lanza rutina de calibración con timeout y soporte de abort.
void calibrate();

// Calibración manual:
void setZeroHere();
bool setMaxHere();            // false si la posición actual < 100 pasos
void setHere(int32_t value);  // compatibilidad con API existente

// Estado actual (seguro desde cualquier tarea/núcleo).
State    state();
int32_t  position();
int32_t  maxPosition();
uint8_t  positionPercent();
bool     isCalibrated();
const char* driverName();

// Loop interno (llamado desde `motor::task`).
void tick();

// Tarea FreeRTOS (se arranca desde main.cpp).
void task(void* arg);

}  // namespace motor
