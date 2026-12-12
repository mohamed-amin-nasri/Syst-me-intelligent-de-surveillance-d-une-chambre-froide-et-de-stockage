#pragma once

#include <Arduino.h>
#include "sensors.h"

struct SystemStatus;
void display_begin();
void display_update(uint32_t now, const SensorData& sensors, const SystemStatus& status);
