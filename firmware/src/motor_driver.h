// AutoRoller — abstracción de driver de motor (IMotorDriver)
// Backends soportados (selección en hardware_profiles.h):
//   - MOTOR_DRIVER_TMC2209     (STEP/DIR FastAccelStepper + StallGuard DIAG)
//   - MOTOR_DRIVER_TMC2208     (STEP/DIR FastAccelStepper)
//   - MOTOR_DRIVER_A4988       (STEP/DIR FastAccelStepper + MS1/MS2/MS3)
//   - MOTOR_DRIVER_DRV8825     (STEP/DIR FastAccelStepper + MS1/MS2/MS3)
//   - MOTOR_DRIVER_ULN2003     (28BYJ-48 medio paso 8 fases + auto desenergizado)
//   - MOTOR_DRIVER_DC_HBRIDGE  (L298N/TB6612/DRV8833 PWM + encoder/estimación)

#pragma once

#include <Arduino.h>

#include "storage.h"

namespace motor {

class IMotorDriver {
public:
    virtual ~IMotorDriver() = default;

    virtual bool begin(const storage::Settings& s) = 0;
    virtual void reloadSettings(const storage::Settings& s) = 0;
    virtual void setSpeedAndAccel(uint32_t speedHz, uint32_t accelHzPerS) = 0;

    virtual void moveTo(int32_t targetSteps) = 0;
    virtual void runContinuous(int8_t dir) = 0;   // -1 = subir/atrás, +1 = bajar/adelante
    virtual void stopMove() = 0;
    virtual void forceStopAndNewPosition(int32_t pos) = 0;
    virtual void setCurrentPosition(int32_t pos) = 0;

    virtual int32_t getCurrentPosition() const = 0;
    virtual bool    isRunning() const = 0;
    virtual void    setHoldTorque(bool hold) = 0;

    virtual void tick() {}  // Usado por backends por software (ULN2003 / DC H-bridge)

    virtual bool supportsStallGuard() const { return false; }
    virtual bool stallDetected() const { return false; }
    virtual const char* driverName() const = 0;
};

IMotorDriver* createDefaultDriver();

}  // namespace motor
