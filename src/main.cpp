#include <Arduino.h>
#include "alarm.h"
#include "config.h"
#include "controller.h"
#include "display.h"
#include "logger.h"
#include "sensors.h"

namespace {
uint32_t lastSerialLog = 0;
SystemState lastLoggedState = SystemState::NORMAL;
AlarmCause lastLoggedCause = AlarmCause::NONE;
bool hasLoggedInitialState = false;
bool previousLightWarning = false;

}

void setup() {
    logger_begin();
    sensors_begin();
    display_begin();
    alarm_begin();
    controller_begin();
    lastSerialLog = millis() - config::SERIAL_LOG_INTERVAL_MS;
}

void loop() {
    const uint32_t now = millis();
    sensors_update(now);
    controller_update(now, sensors_data());
    alarm_update(now, controller_status());
    display_update(now, sensors_data(), controller_status());

    const SystemStatus& status = controller_status();
    if (!hasLoggedInitialState || status.state != lastLoggedState || status.alarmCause != lastLoggedCause) {
        hasLoggedInitialState = true;
        lastLoggedState = status.state;
        lastLoggedCause = status.alarmCause;
        logger_log_state(now, status);
    }

    if (status.lightWarning != previousLightWarning) {
        logger_log_light_warning(now, status.lightWarning);
        previousLightWarning = status.lightWarning;
    }

    if (now - lastSerialLog >= config::SERIAL_LOG_INTERVAL_MS) {
        lastSerialLog = now;
        logger_log_status(now, sensors_data(), status);
    }
}
