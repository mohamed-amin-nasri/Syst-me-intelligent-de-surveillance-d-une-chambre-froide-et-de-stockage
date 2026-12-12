#include "sensors.h"
#include <DHT.h>
#include <DallasTemperature.h>
#include <OneWire.h>
#include "config.h"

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
