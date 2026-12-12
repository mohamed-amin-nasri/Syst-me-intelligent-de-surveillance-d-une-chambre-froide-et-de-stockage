#include "controller.h"
#include "config.h"

namespace {
SystemStatus status;
uint32_t doorOpenedAt = 0;
bool previousDoorOpen = false;
bool criticalTemperatureLatched = false;
bool doorTimeoutLatched = false;
bool sensorFaultLatched = false;
bool lightConditionActive = false;
uint32_t lightDetectedAt = 0;
}

void controller_begin() {
    status = {};
    doorOpenedAt = 0;
    previousDoorOpen = false;
    criticalTemperatureLatched = false;
    doorTimeoutLatched = false;
    sensorFaultLatched = false;
    lightConditionActive = false;
    lightDetectedAt = 0;
    status.initializing = true;
}

void controller_update(uint32_t now, const SensorData& sensors) {
    if (sensors.doorOpen && !previousDoorOpen) doorOpenedAt = now;
    if (!sensors.doorOpen) doorOpenedAt = now;
    previousDoorOpen = sensors.doorOpen;

    status.initializing = !sensors.storageSampleReady || !sensors.ambientSampleReady;
    // Compressor and critical alarm use separate hysteresis thresholds.
    if (!status.initializing && sensors.storageTempValid) {
        if (sensors.storageTempC > config::TEMP_COOLING_ON) status.compressorOn = true;
        else if (sensors.storageTempC <= config::TEMP_COOLING_OFF) status.compressorOn = false;

        if (criticalTemperatureLatched) {
            if (sensors.storageTempC < config::TEMP_CRITICAL_CLEAR) criticalTemperatureLatched = false;
        } else if (sensors.storageTempC > config::TEMP_CRITICAL) {
            criticalTemperatureLatched = true;
        }
    }

    if (!sensors.doorOpen) doorTimeoutLatched = false;
    else if (now - doorOpenedAt > config::DOOR_OPEN_TIMEOUT_MS) doorTimeoutLatched = true;
    sensorFaultLatched = !status.initializing && (!sensors.storageTempValid || !sensors.ambientValid);

    const bool lightCondition = !sensors.doorOpen && sensors.lightLevel < config::LIGHT_ADC_THRESHOLD;
    if (lightCondition && !lightConditionActive) {
        lightConditionActive = true;
        lightDetectedAt = now;
    } else if (!lightCondition) {
        lightConditionActive = false;
    }
    status.lightWarning = lightConditionActive && now - lightDetectedAt > config::LIGHT_WARNING_DELAY_MS;

    // Display priority when multiple independent alarm locks are active: temperature, door, sensor.
    if (criticalTemperatureLatched) status.alarmCause = AlarmCause::TEMP_CRITICAL;
    else if (doorTimeoutLatched) status.alarmCause = AlarmCause::DOOR_TIMEOUT;
    else if (sensorFaultLatched) status.alarmCause = AlarmCause::SENSOR_FAULT;
    else status.alarmCause = AlarmCause::NONE;

    if (status.alarmCause != AlarmCause::NONE) status.state = SystemState::ALARM;
    else if (sensors.doorOpen) status.state = SystemState::DOOR_OPEN;
    else if (status.compressorOn) status.state = SystemState::COOLING;
    else status.state = SystemState::NORMAL;
}

const SystemStatus& controller_status() { return status; }

const char* state_name(SystemState state) {
    switch (state) {
        case SystemState::NORMAL: return "NORMAL";
        case SystemState::COOLING: return "COOLING";
        case SystemState::DOOR_OPEN: return "DOOR_OPEN";
        case SystemState::ALARM: return "ALARM";
    }
    return "UNKNOWN";
}

const char* alarm_cause_name(AlarmCause cause) {
    switch (cause) {
        case AlarmCause::NONE: return "NONE";
        case AlarmCause::TEMP_CRITICAL: return "TEMP_CRITICAL";
        case AlarmCause::DOOR_TIMEOUT: return "DOOR_TIMEOUT";
        case AlarmCause::SENSOR_FAULT: return "SENSOR_FAULT";
    }
    return "UNKNOWN";
}
