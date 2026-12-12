# S.C.C.S. - Smart Cold Chain & Storage Monitoring System

PlatformIO project for an ESP32 cold storage monitoring simulation in Wokwi.

## Structure

- `include/config.h`: GPIO assignments, thresholds and timing constants.
- `src/sensors.cpp`: asynchronous DS18B20 conversion, DHT22, debounced door switch and light sensor.
- `src/controller.cpp`: compressor hysteresis, alarm decisions and system state.
- `src/alarm.cpp`: simulated compressor relay, LEDs and non-blocking buzzer pattern.
- `src/display.cpp`: two-line I2C LCD with changed-line updates.
- `src/logger.cpp` and `include/logger.h`: startup banner and formatted serial status/event logs.
- `src/main.cpp`: module setup and periodic coordination/logging.

## Build and simulate

Open this directory in VS Code with PlatformIO. Build the `esp32dev` environment, then open the project in Wokwi using `diagram.json` and `wokwi.toml`. The relay represents a simulated compressor only.

Door switch wiring uses GPIO27 with `INPUT_PULLUP`: LOW means open. In the Wokwi slide switch, the handle is expected to point right for open and left for closed; confirm this direction in simulation. The door open duration is counted from the debounced opening edge. DS18B20 data uses GPIO4 with a 4.7 kOhm pull-up to 3.3 V.

The LDR is read on GPIO34. In the current Wokwi module, a lower ADC reading represents detected light; with the door closed, sustained light raises a non-critical warning that alternates on the LCD and is logged on the serial monitor. The relay's normally-open contact drives a blue LED through a 220 ohm resistor as a visible simulated compressor load. Check in Wokwi that the LED lights only while the compressor relay is on; if its behavior is reversed, use the relay's NC contact.

## Initial test scenarios

1. Hold the storage temperature near 4 C with the door closed: NORMAL and compressor off.
2. Raise storage temperature above 8 C: critical temperature alarm.
3. Raise above 6 C then lower to 4 C or below: compressor hysteresis.
4. Open the door for more than 30 seconds: DOOR_OPEN then door timeout alarm.
5. Close the door and lower temperature below 7 C: alarm clears when other fault causes are absent.
6. Change temperature, door and light inputs while running: LCD, LEDs and serial output continue updating.

The six scenarios still need to be run in Wokwi and captured as screenshots for the final report.

For the Wokwi Web Editor, run `python tools/export_wokwi.py` and import the files in `wokwi-web/`. The exporter generates a single standalone `sketch.ino` from the modular `src/` and `include/` code, alongside `diagram.json` and `libraries.txt`. Edit the modular source files in the project, then rerun the exporter to update the Web Editor sketch.

## Report and verification

The editable project report is in [`docs/RAPPORT.md`](docs/RAPPORT.md); automated checks and their observed results are in [`docs/TESTS.md`](docs/TESTS.md). The ESP32 build and 15 native controller tests pass. The Wokwi scenarios, screenshots, student/course details, and a public Wokwi link still need to be completed before final submission.
