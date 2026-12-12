#pragma once

#include <Arduino.h>
#include "sensors.h"

enum class SystemState : uint8_t { NORMAL, COOLING, DOOR_OPEN, ALARM };
enum class AlarmCause : uint8_t { NONE, TEMP_CRITICAL, DOOR_TIMEOUT, SENSOR_FAULT };

struct SystemStatus {
    SystemState state = SystemState::NORMAL;
    AlarmCause alarmCause = AlarmCause::NONE;
    bool compressorOn = false;
    bool initializing = true;
    bool lightWarning = false;
};

void controller_begin();
void controller_update(uint32_t now, const SensorData& sensors);
const SystemStatus& controller_status();
const char* state_name(SystemState state);
const char* alarm_cause_name(AlarmCause cause);
