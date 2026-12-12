#pragma once

#include <Arduino.h>

struct SystemStatus;
void alarm_begin();
void alarm_update(uint32_t now, const SystemStatus& status);
