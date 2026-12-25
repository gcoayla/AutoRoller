// AutoRoller — sincronización horaria por NTP + zona horaria POSIX + epoch manual.

#pragma once

#include <Arduino.h>
#include <time.h>

#include "storage.h"

namespace timesync {

void   begin(const storage::Settings& settings);
void   reconfigureFromSettings(const storage::Settings& settings);
bool   setManualEpoch(time_t epoch);
void   loop();
bool   isSynced();
String currentLocalTime();      // "HH:MM:SS"
String currentLocalDateTime();  // "YYYY-MM-DD HH:MM:SS"

}  // namespace timesync
