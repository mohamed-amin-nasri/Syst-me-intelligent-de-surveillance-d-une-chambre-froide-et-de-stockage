#include "display.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <cstring>
#include "config.h"
#include "controller.h"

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
