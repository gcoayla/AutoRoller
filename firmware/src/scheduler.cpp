#include "scheduler.h"

#include <Arduino.h>
#include <time.h>

#include "config.h"
#include "motor_controller.h"
#include "settings_lock.h"
#include "time_sync.h"
#include "validation.h"

namespace scheduler {

static storage::Settings*          s_settings = nullptr;
static validation::ScheduleFireMark s_lastFired[SCHEDULER_MAX_ENTRIES];

void begin(storage::Settings& settings) {
    s_settings = &settings;
    for (size_t i = 0; i < SCHEDULER_MAX_ENTRIES; ++i) {
        s_lastFired[i].reset();
    }
}

void resetSlot(uint8_t idx) {
    if (idx >= SCHEDULER_MAX_ENTRIES) return;
    SettingsLock l;
    s_lastFired[idx].reset();
}

void loop() {
    if (!s_settings) return;
    if (!timesync::isSynced()) return;

    // No interrumpir calibración ni disparar en estado de fallo.
    motor::State mst = motor::state();
    if (mst == motor::State::CALIBRATING || mst == motor::State::FAULT) return;

    time_t now = time(nullptr);
    struct tm tm{};
    localtime_r(&now, &tm);

    // tm_wday: 0=Dom..6=Sab -> 0=Lun..6=Dom (mismo formato que la web).
    uint8_t dayBit = (tm.tm_wday == 0) ? 6 : static_cast<uint8_t>(tm.tm_wday - 1);

    storage::ScheduleEntry snapshot[SCHEDULER_MAX_ENTRIES];
    {
        SettingsLock l;
        for (size_t i = 0; i < SCHEDULER_MAX_ENTRIES; ++i) {
            snapshot[i] = s_settings->schedules[i];
        }
    }

    for (size_t i = 0; i < SCHEDULER_MAX_ENTRIES; ++i) {
        const auto& e = snapshot[i];
        if (!e.enabled) continue;
        if (e.hour != tm.tm_hour) continue;
        if (e.minute != tm.tm_min) continue;
        if (!(e.days_mask & (1u << dayBit))) continue;

        bool already = false;
        {
            SettingsLock l;
            already = s_lastFired[i].alreadyFired(tm.tm_year, tm.tm_yday, tm.tm_hour, tm.tm_min);
            if (!already) {
                s_lastFired[i].markFired(tm.tm_year, tm.tm_yday, tm.tm_hour, tm.tm_min);
            }
        }
        if (already) continue;

        Serial.printf("[SCHED] disparando #%d → %u%%\n", (int)i, e.target_pct);
        motor::moveToPercent(e.target_pct);
    }
}

}  // namespace scheduler
