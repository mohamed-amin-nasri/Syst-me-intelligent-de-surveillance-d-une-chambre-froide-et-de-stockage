#include "logger.h"
#include "config.h"

void logger_begin() {
    Serial.begin(config::SERIAL_BAUD_RATE);
    Serial.write("\x1B[3J\x1B[2J\x1B[H");
    Serial.flush();
    Serial.printf("SCCS cold-chain monitor | %lu baud\n",
                  static_cast<unsigned long>(config::SERIAL_BAUD_RATE));
    Serial.println("T=temp A=ambient H=humidity D=door");
    Serial.println("L=light S=state C=compressor");
    Serial.println("--------------------------------");
}

void logger_log_status(uint32_t now, const SensorData& sensors, const SystemStatus& status) {
    const char* stateCode = "?";
    switch (status.state) {
        case SystemState::NORMAL: stateCode = "N"; break;
        case SystemState::COOLING: stateCode = "C"; break;
        case SystemState::DOOR_OPEN: stateCode = "D"; break;
        case SystemState::ALARM: stateCode = "A"; break;
    }
    char line[64];
    char storage[8];
    char ambient[8];
    char humidity[8];
    if (sensors.storageTempValid) snprintf(storage, sizeof(storage), "%.1f", sensors.storageTempC);
    else snprintf(storage, sizeof(storage), "?");
    if (sensors.ambientValid) {
        snprintf(ambient, sizeof(ambient), "%.1f", sensors.ambientTempC);
        snprintf(humidity, sizeof(humidity), "%.0f%%", sensors.humidity);
    } else {
        snprintf(ambient, sizeof(ambient), "?");
        snprintf(humidity, sizeof(humidity), "?");
    }
    snprintf(line, sizeof(line), "[%lu] T%s A%s H%s D%c L%u S%s C%d",
             static_cast<unsigned long>(now), storage, ambient, humidity,
             sensors.doorOpen ? 'O' : 'C', static_cast<unsigned int>(sensors.lightLevel), stateCode,
             status.compressorOn ? 1 : 0);
    Serial.println(line);
}

void logger_log_state(uint32_t now, const SystemStatus& status) {
    Serial.printf("[EVENT %7lu ms] state=%s alarm=%s\n",
                  static_cast<unsigned long>(now), state_name(status.state),
                  alarm_cause_name(status.alarmCause));
}

void logger_log_light_warning(uint32_t now, bool active) {
    Serial.printf("[EVENT %7lu ms] light_warning=%s\n",
                  static_cast<unsigned long>(now), active ? "START" : "END");
}
