#pragma once

#include <Arduino.h>
#include "controller.h"
#include "sensors.h"

void logger_begin();
void logger_log_status(uint32_t now, const SensorData& sensors, const SystemStatus& status);
void logger_log_state(uint32_t now, const SystemStatus& status);
void logger_log_light_warning(uint32_t now, bool active);
