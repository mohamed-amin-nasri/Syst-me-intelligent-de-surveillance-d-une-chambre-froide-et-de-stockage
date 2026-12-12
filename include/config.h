#pragma once

#include <Arduino.h>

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
