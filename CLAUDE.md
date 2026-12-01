# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Single-file ESP8266/ESP32 Arduino sketch (`#if defined(ESP32)` selects `WebServer`, AP name and pins; ESP32 pins are placeholders) (`rocky.ino`) that turns a Sonoff Mini (or Wemos D1 mini) into a timed coffee-grinder controller: a button press switches a relay on for `grindTime` ms, then off. No build system in the repo; it is built and flashed with the Arduino IDE or `arduino-cli` (ESP8266 core). Required libraries: WiFiManager, ArduinoOTA (bundled with the core), ESP8266WebServer/WebServer, EEPROM (all bundled with the core).

No tests or linter exist.

## Commands

```bash
# Compile (adjust FQBN to the board; Sonoff Mini = generic ESP8266 module)
arduino-cli compile --fqbn esp8266:esp8266:generic rocky.ino
# Flash over serial
arduino-cli upload --fqbn esp8266:esp8266:generic -p <port> rocky.ino
```

After first flash, updates can go over WiFi via ArduinoOTA. Debug serial runs at 230400 baud (`DEBUG_SERIAL` define at top of file toggles `DEBUG_PRINTF`).

## Architecture

- **Hardware pins**: `BUTTON_PIN`/`RELAY_PIN` are set for the Sonoff Mini (4 / 12); Wemos D1 mini values are commented out above them. Swap the block when changing boards.
- **State machine in `loop()`**, driven by `button`, `relay`, `grindStop`, `lastUpMillis`, `lastDownMillis` (all globals):
  - Press while idle → relay on, `grindStop = now + grindTime`.
  - Press while grinding → relay off.
  - Release after a hold >2 s → relay off (manual hold-to-grind override).
  - Otherwise relay auto-off once `now > grindStop` and the button is up.
  - Edges within 100 ms of the previous edge are ignored (debounce).
- **WiFi**: `WiFiManager` captive portal (AP `ESP8266-Rocky` / `ESP32-Rocky`, 180 s timeout) in `setup()`; the sketch continues without WiFi if it never connects.
- **HTTP**: `GET /` on port 80 returns state as JSON; `?time=<ms>` sets `grindTime`.

## Persistence

`grindTime` is stored in EEPROM (flash-emulated, 4 bytes at offset 0), loaded in `setup()` and written on `?time=`. Values outside 1..`MAX_GRIND_TIME` (60 s) are rejected on write and ignored on load, falling back to the 24 s default. `Preferences` is ESP32-only; don't reintroduce it.
