#pragma once

#include <Arduino.h>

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
