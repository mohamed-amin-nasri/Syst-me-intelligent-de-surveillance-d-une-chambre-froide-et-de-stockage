#include <unity.h>
#include "config.h"
#include "controller.h"

namespace {
uint32_t fakeMillis = 0;

SensorData validSensors(float temperature, bool doorOpen = false) {
    SensorData sensors;
    sensors.storageTempC = temperature;
    sensors.ambientTempC = 22.0F;
    sensors.humidity = 45.0F;
    sensors.doorOpen = doorOpen;
    sensors.lightLevel = config::LIGHT_ADC_THRESHOLD;
    sensors.storageTempValid = true;
    sensors.ambientValid = true;
    sensors.storageSampleReady = true;
    sensors.ambientSampleReady = true;
    return sensors;
}

void tick(uint32_t elapsedMs, const SensorData& sensors) {
    fakeMillis += elapsedMs;
    controller_update(fakeMillis, sensors);
}

void assertState(SystemState expected) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(expected),
                          static_cast<int>(controller_status().state));
}

void assertCause(AlarmCause expected) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(expected),
                          static_cast<int>(controller_status().alarmCause));
}

void test_normal_temperature_band_is_idle() {
    const SensorData sensors = validSensors(5.0F);
    controller_update(fakeMillis, sensors);
    assertState(SystemState::NORMAL);
    assertCause(AlarmCause::NONE);
    TEST_ASSERT_FALSE(controller_status().compressorOn);
}

void test_temperature_above_cooling_on_starts_compressor() {
    tick(1, validSensors(config::TEMP_COOLING_ON + 0.1F));
    assertState(SystemState::COOLING);
    TEST_ASSERT_TRUE(controller_status().compressorOn);
    assertCause(AlarmCause::NONE);
}

void test_hysteresis_preserves_previous_compressor_state() {
    tick(1, validSensors(5.0F));
    TEST_ASSERT_FALSE(controller_status().compressorOn);
    assertState(SystemState::NORMAL);

    tick(1, validSensors(config::TEMP_COOLING_ON + 0.1F));
    TEST_ASSERT_TRUE(controller_status().compressorOn);
    tick(1, validSensors(5.0F));
    TEST_ASSERT_TRUE(controller_status().compressorOn);
    assertState(SystemState::COOLING);
    assertCause(AlarmCause::NONE);
}

void test_temperature_at_cooling_off_stops_compressor() {
    tick(1, validSensors(6.1F));
    TEST_ASSERT_TRUE(controller_status().compressorOn);
    tick(1, validSensors(config::TEMP_COOLING_OFF));
    TEST_ASSERT_FALSE(controller_status().compressorOn);
    assertState(SystemState::NORMAL);
}

void test_critical_temperature_hysteresis_edges() {
    tick(1, validSensors(config::TEMP_CRITICAL));
    assertState(SystemState::COOLING);
    assertCause(AlarmCause::NONE);

    tick(1, validSensors(config::TEMP_CRITICAL + 0.1F));
    assertState(SystemState::ALARM);
    assertCause(AlarmCause::TEMP_CRITICAL);

    tick(1, validSensors(7.5F));
    assertCause(AlarmCause::TEMP_CRITICAL);
    tick(1, validSensors(config::TEMP_CRITICAL_CLEAR));
    assertCause(AlarmCause::TEMP_CRITICAL);
    tick(1, validSensors(config::TEMP_CRITICAL_CLEAR - 0.1F));
    assertCause(AlarmCause::NONE);
}

void test_door_timeout_strict_boundary_and_close_reset() {
    tick(1, validSensors(5.0F, true));
    assertState(SystemState::DOOR_OPEN);
    assertCause(AlarmCause::NONE);

    tick(config::DOOR_OPEN_TIMEOUT_MS - 1, validSensors(5.0F, true));
    assertState(SystemState::DOOR_OPEN);
    tick(1, validSensors(5.0F, true));
    assertState(SystemState::DOOR_OPEN); // Exactly 30 seconds is not "more than" 30 seconds.
    tick(1, validSensors(5.0F, true));
    assertState(SystemState::ALARM);
    assertCause(AlarmCause::DOOR_TIMEOUT);

    tick(1, validSensors(5.0F, false));
    assertState(SystemState::NORMAL);
    assertCause(AlarmCause::NONE);

    tick(1, validSensors(5.0F, true));
    tick(config::DOOR_OPEN_TIMEOUT_MS - 1, validSensors(5.0F, true));
    assertState(SystemState::DOOR_OPEN);
}

void test_door_timeout_survives_millis_rollover() {
    fakeMillis = UINT32_MAX - 10000U;
    controller_begin();
    tick(1, validSensors(5.0F, true));
    tick(config::DOOR_OPEN_TIMEOUT_MS - 1, validSensors(5.0F, true));
    assertState(SystemState::DOOR_OPEN);
    tick(2, validSensors(5.0F, true));
    assertState(SystemState::ALARM);
    assertCause(AlarmCause::DOOR_TIMEOUT);
}

void test_cleared_alarm_returns_to_temperature_state() {
    tick(1, validSensors(8.5F));
    assertState(SystemState::ALARM);
    TEST_ASSERT_TRUE(controller_status().compressorOn);

    tick(1, validSensors(6.9F));
    assertCause(AlarmCause::NONE);
    assertState(SystemState::COOLING);
    TEST_ASSERT_TRUE(controller_status().compressorOn);

    tick(1, validSensors(4.0F));
    assertState(SystemState::NORMAL);
    TEST_ASSERT_FALSE(controller_status().compressorOn);
}

void test_disconnected_and_nan_sensors_raise_sensor_fault() {
    SensorData sensors = validSensors(5.0F);
    sensors.storageTempC = -127.0F; // DallasTemperature DEVICE_DISCONNECTED_C
    sensors.storageTempValid = false;
    tick(1, sensors);
    assertState(SystemState::ALARM);
    assertCause(AlarmCause::SENSOR_FAULT);

    sensors = validSensors(5.0F);
    sensors.storageTempC = NAN;
    sensors.storageTempValid = false;
    tick(1, sensors);
    assertCause(AlarmCause::SENSOR_FAULT);

    sensors = validSensors(5.0F);
    sensors.ambientTempC = NAN;
    sensors.humidity = NAN;
    sensors.ambientValid = false;
    tick(1, sensors);
    assertCause(AlarmCause::SENSOR_FAULT);
}

void test_out_of_range_storage_sample_faults_then_recovers_to_normal() {
    SensorData sensors = validSensors(70.0F);
    sensors.storageTempValid = false;
    tick(1, sensors);
    assertState(SystemState::ALARM);
    assertCause(AlarmCause::SENSOR_FAULT);

    tick(1, validSensors(5.0F));
    assertState(SystemState::NORMAL);
    assertCause(AlarmCause::NONE);
    TEST_ASSERT_FALSE(controller_status().compressorOn);
}

void test_critical_latch_survives_temporary_sensor_fault() {
    tick(1, validSensors(8.5F));
    assertCause(AlarmCause::TEMP_CRITICAL);

    SensorData sensors = validSensors(8.5F);
    sensors.storageTempC = -127.0F;
    sensors.storageTempValid = false;
    tick(1, sensors);
    // The independent temperature lock keeps the existing cause priority while active.
    assertCause(AlarmCause::TEMP_CRITICAL);
    TEST_ASSERT_TRUE(controller_status().compressorOn);

    tick(1, validSensors(7.5F));
    assertState(SystemState::ALARM);
    assertCause(AlarmCause::TEMP_CRITICAL);
}

void test_temperature_latch_survives_door_timeout_and_close() {
    tick(1, validSensors(8.5F));
    assertCause(AlarmCause::TEMP_CRITICAL);

    tick(1, validSensors(8.5F, true));
    tick(config::DOOR_OPEN_TIMEOUT_MS + 1, validSensors(8.5F, true));
    assertState(SystemState::ALARM);
    // Temperature keeps display priority while both locks are active.
    assertCause(AlarmCause::TEMP_CRITICAL);

    tick(1, validSensors(7.5F, false));
    assertState(SystemState::ALARM);
    assertCause(AlarmCause::TEMP_CRITICAL);

    tick(1, validSensors(6.9F));
    assertState(SystemState::COOLING);
    assertCause(AlarmCause::NONE);
}

void test_door_open_temperature_and_threshold_equalities() {
    tick(1, validSensors(config::TEMP_COOLING_ON));
    TEST_ASSERT_FALSE(controller_status().compressorOn);
    assertState(SystemState::NORMAL);

    tick(1, validSensors(config::TEMP_COOLING_ON + 0.1F, true));
    assertState(SystemState::DOOR_OPEN);
    TEST_ASSERT_TRUE(controller_status().compressorOn);

    tick(1, validSensors(config::TEMP_COOLING_OFF, true));
    TEST_ASSERT_FALSE(controller_status().compressorOn);
    assertState(SystemState::DOOR_OPEN);
}

void test_light_warning_requires_sustained_dark_ldr_with_closed_door() {
    SensorData sensors = validSensors(5.0F);
    sensors.lightLevel = config::LIGHT_ADC_THRESHOLD - 1;
    tick(1, sensors);
    TEST_ASSERT_FALSE(controller_status().lightWarning);

    tick(config::LIGHT_WARNING_DELAY_MS - 1, sensors);
    TEST_ASSERT_FALSE(controller_status().lightWarning);
    tick(1, sensors);
    TEST_ASSERT_FALSE(controller_status().lightWarning);
    tick(1, sensors);
    TEST_ASSERT_TRUE(controller_status().lightWarning);
    assertState(SystemState::NORMAL);
    assertCause(AlarmCause::NONE);

    sensors.lightLevel = config::LIGHT_ADC_THRESHOLD;
    tick(1, sensors);
    TEST_ASSERT_FALSE(controller_status().lightWarning);

    sensors.lightLevel = config::LIGHT_ADC_THRESHOLD - 1;
    tick(1, sensors);
    tick(config::LIGHT_WARNING_DELAY_MS + 1, sensors);
    TEST_ASSERT_TRUE(controller_status().lightWarning);
    sensors.doorOpen = true;
    tick(1, sensors);
    TEST_ASSERT_FALSE(controller_status().lightWarning);
}

void test_startup_waits_for_first_sensor_attempts_without_false_fault() {
    SensorData sensors = validSensors(8.5F);
    sensors.storageSampleReady = false;
    sensors.ambientSampleReady = false;
    sensors.storageTempValid = false;
    sensors.ambientValid = false;
    tick(1, sensors);
    TEST_ASSERT_TRUE(controller_status().initializing);
    TEST_ASSERT_FALSE(controller_status().compressorOn);
    assertCause(AlarmCause::NONE);

    sensors.storageSampleReady = true;
    tick(1, sensors);
    TEST_ASSERT_TRUE(controller_status().initializing);
    assertCause(AlarmCause::NONE);

    sensors.ambientSampleReady = true;
    sensors.storageTempValid = true;
    sensors.ambientValid = true;
    tick(1, sensors);
    TEST_ASSERT_FALSE(controller_status().initializing);
    TEST_ASSERT_TRUE(controller_status().compressorOn);
    assertCause(AlarmCause::TEMP_CRITICAL);
}
}

void setUp() {
    fakeMillis = 100;
    // Drive the hidden previous-door edge state closed so cases start independently.
    controller_update(fakeMillis, validSensors(5.0F, false));
    controller_begin();
}

void tearDown() {}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_normal_temperature_band_is_idle);
    RUN_TEST(test_temperature_above_cooling_on_starts_compressor);
    RUN_TEST(test_hysteresis_preserves_previous_compressor_state);
    RUN_TEST(test_temperature_at_cooling_off_stops_compressor);
    RUN_TEST(test_critical_temperature_hysteresis_edges);
    RUN_TEST(test_door_timeout_strict_boundary_and_close_reset);
    RUN_TEST(test_door_timeout_survives_millis_rollover);
    RUN_TEST(test_cleared_alarm_returns_to_temperature_state);
    RUN_TEST(test_disconnected_and_nan_sensors_raise_sensor_fault);
    RUN_TEST(test_out_of_range_storage_sample_faults_then_recovers_to_normal);
    RUN_TEST(test_critical_latch_survives_temporary_sensor_fault);
    RUN_TEST(test_temperature_latch_survives_door_timeout_and_close);
    RUN_TEST(test_door_open_temperature_and_threshold_equalities);
    RUN_TEST(test_light_warning_requires_sustained_dark_ldr_with_closed_door);
    RUN_TEST(test_startup_waits_for_first_sensor_attempts_without_false_fault);
    return UNITY_END();
}
