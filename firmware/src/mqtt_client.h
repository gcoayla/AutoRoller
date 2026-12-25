// AutoRoller — cliente MQTT (opcional, con TLS y Home Assistant Discovery)
//
// Topics:
//   <base>/<hostname>/cmd/set       (payload estricto: 0..100)
//   <base>/<hostname>/cmd/open
//   <base>/<hostname>/cmd/close
//   <base>/<hostname>/cmd/stop
//   <base>/<hostname>/cmd/calibrate
//   <base>/<hostname>/cmd/command   (OPEN | CLOSE | STOP | CALIBRATE)
//   <base>/<hostname>/cmd/favorite  (índice 0..5)
//   <base>/<hostname>/state         (JSON con estado)
//   <base>/<hostname>/availability  (online / offline, retain + LWT)
//   homeassistant/cover/<hostname>/config (auto-discovery)

#pragma once

#include <Arduino.h>

#include "storage.h"

namespace mqtt {

void begin(storage::Settings& settings);
void reconfigureFromSettings();
void loop();
void publishState();

bool isEnabled();
bool isConnected();

}  // namespace mqtt
