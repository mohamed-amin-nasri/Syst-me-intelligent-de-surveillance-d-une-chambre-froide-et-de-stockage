#include "alarm.h"
#include "config.h"
#include "controller.h"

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
