// Generated from ../include and ../src by tools/export_wokwi.py.
// Edit the modular source files, then rerun the exporter to refresh this sketch.
#include <Arduino.h>
#include <DHT.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <cstring>

// ---- config.h ----
namespace config {
constexpr uint8_t PIN_STORAGE_TEMP = 4;
constexpr uint8_t PIN_AMBIENT_DHT = 15;
constexpr uint8_t PIN_DOOR = 27;
constexpr uint8_t PIN_LIGHT = 34;
constexpr uint8_t PIN_LCD_SDA = 21;
constexpr uint8_t PIN_LCD_SCL = 22;
constexpr uint8_t PIN_COMPRESSOR = 26;
constexpr uint8_t PIN_BUZZER = 25;
constexpr uint8_t PIN_LED_GREEN = 13;
constexpr uint8_t PIN_LED_YELLOW = 14;
constexpr uint8_t PIN_LED_RED = 33;

constexpr uint8_t LCD_ADDRESS = 0x27;
constexpr uint8_t LCD_COLUMNS = 16;
constexpr uint8_t LCD_ROWS = 2;
// Scenario thresholds; adjust these for the simulation, not as universal limits.
constexpr float TEMP_COOLING_ON = 6.0F;
constexpr float TEMP_COOLING_OFF = 4.0F;
constexpr float TEMP_CRITICAL = 8.0F;
constexpr float TEMP_CRITICAL_CLEAR = 7.0F;
constexpr uint32_t DOOR_OPEN_TIMEOUT_MS = 30000;
constexpr uint32_t SENSOR_READ_INTERVAL_MS = 1000;
// The DHT22 needs a slower polling interval than the DS18B20 conversion cycle.
constexpr uint32_t DHT_READ_INTERVAL_MS = 2000;
constexpr uint32_t DISPLAY_INTERVAL_MS = 500;
constexpr uint32_t DISPLAY_WARNING_INTERVAL_MS = 2000;
constexpr uint32_t DOOR_DEBOUNCE_MS = 50;
constexpr uint32_t DS18B20_CONVERSION_MS = 750;
constexpr uint16_t LIGHT_ADC_THRESHOLD = 2000;
constexpr uint32_t LIGHT_WARNING_DELAY_MS = 5000;
constexpr uint32_t DOOR_OPEN_LED_BLINK_MS = 500;
constexpr uint32_t BUZZER_INTERVAL_MS = 400;
constexpr uint32_t BUZZER_FREQUENCY_HZ = 2000;
constexpr uint32_t SERIAL_LOG_INTERVAL_MS = 2000;
constexpr uint32_t SERIAL_BAUD_RATE = 115200;
constexpr float STORAGE_TEMP_MIN_C = -30.0F;
constexpr float STORAGE_TEMP_MAX_C = 60.0F;
}

// ---- sensors.h ----
struct SensorData {
    float storageTempC = NAN;
    float ambientTempC = NAN;
    float humidity = NAN;
    bool doorOpen = false;
    uint16_t lightLevel = 0;
    bool storageTempValid = false;
    bool ambientValid = false;
    bool storageSampleReady = false;
    bool ambientSampleReady = false;
};

void sensors_begin();
void sensors_update(uint32_t now);
const SensorData& sensors_data();

// ---- controller.h ----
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

// ---- alarm.h ----
struct SystemStatus;
void alarm_begin();
void alarm_update(uint32_t now, const SystemStatus& status);

// ---- display.h ----
struct SystemStatus;
void display_begin();
void display_update(uint32_t now, const SensorData& sensors, const SystemStatus& status);

// ---- logger.h ----
void logger_begin();
void logger_log_status(uint32_t now, const SensorData& sensors, const SystemStatus& status);
void logger_log_state(uint32_t now, const SystemStatus& status);
void logger_log_light_warning(uint32_t now, bool active);

// ---- sensors.cpp ----
namespace {
OneWire oneWire(config::PIN_STORAGE_TEMP);
DallasTemperature storageSensor(&oneWire);
DHT ambientSensor(config::PIN_AMBIENT_DHT, DHT22);
SensorData currentData;
uint32_t lastStorageRequestAt = 0;
uint32_t lastAmbientReadAt = 0;
uint32_t conversionRequestedAt = 0;
bool conversionPending = false;
bool rawDoorOpen = false;
bool stableDoorOpen = false;
uint32_t doorChangedAt = 0;
}

void sensors_begin() {
    pinMode(config::PIN_DOOR, INPUT_PULLUP);
    pinMode(config::PIN_LIGHT, INPUT);
    storageSensor.begin();
    storageSensor.setWaitForConversion(false);
    ambientSensor.begin();
    lastAmbientReadAt = millis();
    rawDoorOpen = digitalRead(config::PIN_DOOR) == LOW;
    stableDoorOpen = rawDoorOpen;
    currentData.doorOpen = stableDoorOpen;
    storageSensor.requestTemperatures();
    conversionRequestedAt = millis();
    conversionPending = true;
}

void sensors_update(uint32_t now) {
    const bool doorReading = digitalRead(config::PIN_DOOR) == LOW;
    if (doorReading != rawDoorOpen) {
        rawDoorOpen = doorReading;
        doorChangedAt = now;
    }
    if (rawDoorOpen != stableDoorOpen && now - doorChangedAt >= config::DOOR_DEBOUNCE_MS) {
        stableDoorOpen = rawDoorOpen;
        currentData.doorOpen = stableDoorOpen;
    }
    currentData.lightLevel = analogRead(config::PIN_LIGHT);

    // Read only after the asynchronous DS18B20 conversion interval has elapsed.
    if (conversionPending && now - conversionRequestedAt >= config::DS18B20_CONVERSION_MS) {
        const float value = storageSensor.getTempCByIndex(0);
        currentData.storageTempC = value;
        currentData.storageTempValid = value != DEVICE_DISCONNECTED_C &&
                                       value >= config::STORAGE_TEMP_MIN_C &&
                                       value <= config::STORAGE_TEMP_MAX_C;
        currentData.storageSampleReady = true;
        conversionPending = false;
    }
    if (now - lastAmbientReadAt >= config::DHT_READ_INTERVAL_MS) {
        lastAmbientReadAt = now;
        const float temperature = ambientSensor.readTemperature();
        const float humidity = ambientSensor.readHumidity();
        currentData.ambientTempC = temperature;
        currentData.humidity = humidity;
        currentData.ambientValid = !isnan(temperature) && !isnan(humidity);
        currentData.ambientSampleReady = true;
    }
    if (!conversionPending && now - lastStorageRequestAt >= config::SENSOR_READ_INTERVAL_MS) {
        lastStorageRequestAt = now;
        storageSensor.requestTemperatures();
        conversionRequestedAt = now;
        conversionPending = true;
    }
}

const SensorData& sensors_data() { return currentData; }

// ---- controller.cpp ----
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

// ---- alarm.cpp ----
namespace {
uint32_t lastBuzzerToggle = 0;
bool buzzerOn = false;
bool alarmWasActive = false;
bool doorBlinkActive = false;
bool doorLedOn = true;
uint32_t doorLedToggledAt = 0;
}

void alarm_begin() {
    pinMode(config::PIN_COMPRESSOR, OUTPUT);
    pinMode(config::PIN_BUZZER, OUTPUT);
    pinMode(config::PIN_LED_GREEN, OUTPUT);
    pinMode(config::PIN_LED_YELLOW, OUTPUT);
    pinMode(config::PIN_LED_RED, OUTPUT);
    digitalWrite(config::PIN_COMPRESSOR, LOW);
    digitalWrite(config::PIN_LED_GREEN, LOW);
    digitalWrite(config::PIN_LED_YELLOW, LOW);
    digitalWrite(config::PIN_LED_RED, LOW);
    noTone(config::PIN_BUZZER);
}

void alarm_update(uint32_t now, const SystemStatus& status) {
    if (status.initializing) {
        digitalWrite(config::PIN_COMPRESSOR, LOW);
        digitalWrite(config::PIN_LED_GREEN, LOW);
        digitalWrite(config::PIN_LED_YELLOW, LOW);
        digitalWrite(config::PIN_LED_RED, LOW);
        if (buzzerOn) noTone(config::PIN_BUZZER);
        buzzerOn = false;
        alarmWasActive = false;
        return;
    }
    digitalWrite(config::PIN_COMPRESSOR, status.compressorOn ? HIGH : LOW);
    digitalWrite(config::PIN_LED_GREEN, status.state == SystemState::NORMAL ? HIGH : LOW);
    bool yellowOn = status.state == SystemState::COOLING;
    if (status.state == SystemState::DOOR_OPEN) {
        // Blink the door indicator without blocking sensor and alarm updates.
        if (!doorBlinkActive) {
            doorBlinkActive = true;
            doorLedOn = true;
            doorLedToggledAt = now;
        } else if (now - doorLedToggledAt >= config::DOOR_OPEN_LED_BLINK_MS) {
            doorLedToggledAt = now;
            doorLedOn = !doorLedOn;
        }
        yellowOn = doorLedOn;
    } else {
        doorBlinkActive = false;
    }
    digitalWrite(config::PIN_LED_YELLOW, yellowOn ? HIGH : LOW);
    digitalWrite(config::PIN_LED_RED, status.state == SystemState::ALARM ? HIGH : LOW);

    const bool alarmActive = status.state == SystemState::ALARM;
    if (!alarmActive) {
        if (buzzerOn) noTone(config::PIN_BUZZER);
        buzzerOn = false;
        alarmWasActive = false;
    } else if (!alarmWasActive) {
        alarmWasActive = true;
        buzzerOn = false;
        lastBuzzerToggle = now;
    } else if (now - lastBuzzerToggle >= config::BUZZER_INTERVAL_MS) {
        lastBuzzerToggle = now;
        buzzerOn = !buzzerOn;
        if (buzzerOn) tone(config::PIN_BUZZER, config::BUZZER_FREQUENCY_HZ);
        else noTone(config::PIN_BUZZER);
    }
}

// ---- display.cpp ----
namespace {
LiquidCrystal_I2C lcd(config::LCD_ADDRESS, config::LCD_COLUMNS, config::LCD_ROWS);
uint32_t lastDisplayUpdate = 0;
uint32_t warningPhaseChangedAt = 0;
bool warningPhase = false;
char previousLines[config::LCD_ROWS][config::LCD_COLUMNS + 1] = {{0}};
}

void display_begin() {
    Wire.begin(config::PIN_LCD_SDA, config::PIN_LCD_SCL);
    lcd.init();
    lcd.backlight();
}

void display_update(uint32_t now, const SensorData& sensors, const SystemStatus& status) {
    if (now - lastDisplayUpdate < config::DISPLAY_INTERVAL_MS) return;
    lastDisplayUpdate = now;
    if (status.lightWarning) {
        // Alternate the advisory with the normal door line on a millis-based timer.
        if (now - warningPhaseChangedAt >= config::DISPLAY_WARNING_INTERVAL_MS) {
            warningPhaseChangedAt = now;
            warningPhase = !warningPhase;
        }
    } else {
        warningPhase = false;
        warningPhaseChangedAt = now;
    }
    char lines[config::LCD_ROWS][config::LCD_COLUMNS + 1] = {};
    if (status.initializing) {
        snprintf(lines[0], sizeof(lines[0]), "SCCS INITIALISE");
        snprintf(lines[1], sizeof(lines[1]), "INIT...");
    } else if (sensors.storageTempValid && sensors.ambientValid) {
        snprintf(lines[0], sizeof(lines[0]), "T:%4.1fC H:%2.0f%%", sensors.storageTempC, sensors.humidity);
    } else if (sensors.storageTempValid) {
        snprintf(lines[0], sizeof(lines[0]), "T:%4.1fC H:--%%", sensors.storageTempC);
    }
    else snprintf(lines[0], sizeof(lines[0]), "T:--.-C H:--%%");
    if (status.initializing) {
        // Keep the explicit startup message until both first sensor attempts finish.
    } else if (status.state == SystemState::ALARM) {
        if (status.alarmCause == AlarmCause::TEMP_CRITICAL) snprintf(lines[1], sizeof(lines[1]), "ALM:TEMP HIGH");
        else if (status.alarmCause == AlarmCause::DOOR_TIMEOUT) snprintf(lines[1], sizeof(lines[1]), "ALM:DOOR 30s");
        else snprintf(lines[1], sizeof(lines[1]), "ALM:SENSOR");
    } else if (status.lightWarning && warningPhase) {
        snprintf(lines[1], sizeof(lines[1]), "WARN:LIGHT D:CLS");
    } else {
        snprintf(lines[1], sizeof(lines[1]), "%-9s D:%s", state_name(status.state), sensors.doorOpen ? "OPEN" : "CLS");
    }
    for (uint8_t row = 0; row < config::LCD_ROWS; ++row) {
        for (uint8_t col = strlen(lines[row]); col < config::LCD_COLUMNS; ++col) lines[row][col] = ' ';
        lines[row][config::LCD_COLUMNS] = '\0';
        if (strncmp(previousLines[row], lines[row], config::LCD_COLUMNS) != 0) {
            lcd.setCursor(0, row);
            lcd.print(lines[row]);
            strncpy(previousLines[row], lines[row], config::LCD_COLUMNS + 1);
        }
    }
}

// ---- logger.cpp ----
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

// ---- main.cpp ----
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
