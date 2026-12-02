# Rocky

Timed dosing for a **Rancilio Rocky** coffee grinder (the non-doser "SD" version), using a Sonoff Mini WiFi relay.

The Rocky is a solid, long-lived grinder, but it has no timer: you hold the button and stop when it looks right. This project adds a precisely timed grind. Press the original button once, the motor runs for a configured number of seconds, then stops. The time is adjustable over WiFi, so you can dial in the dose for a given bean or grind setting.

## Features

- **One-press timed grind**: the original Rocky push-button starts a grind of a configurable length. Default: **24 s**.
- **Press again to stop early**: a press while grinding stops the motor.
- **Hold-to-grind override**: hold the button for more than 2 s and the motor runs until you let go.
- **Configurable over WiFi**: set the grind time with a plain HTTP request. The value is stored in flash and survives power cycles.
- **WiFi provisioning portal**: no WiFi credentials in the source; configure them from a phone.
- **OTA updates**: re-flash over WiFi without opening the machine again.
- **Original controls untouched**: the main switch (IG) and the button (PS) stay where they are.

## How it works

The Rocky's push-button (PS) normally sits in series with the grinder motor. In this project it is disconnected from the motor circuit and wired to the Sonoff's switch input (S1/S2) instead. The motor is wired to the Sonoff's relay output. The firmware watches the button and switches the relay.

| Action | Result |
|---|---|
| Press button while idle | Relay on, grind starts; auto-stops after `grindTime` |
| Press button while grinding | Relay off immediately |
| Hold button > 2 s, then release | Relay off on release (manual grinding as on an unmodified Rocky) |
| Release button after a short press | Grind continues until `grindTime` has elapsed |
| Button held when `grindTime` has elapsed | Motor keeps running until the button is released |

Button edges closer than 100 ms to the previous edge are ignored (debounce).

## Hardware

- A Rancilio Rocky SD (non-doser) grinder. Schematic: Rancilio `Se_638`, "Rocky SD 110V - 230V".
- A Sonoff Mini WiFi relay (see [Hardware status](#hardware-status) for which variant the code targets).
- Basic wiring supplies (ferrules, spare wire of the right gauge, insulation) and a way to flash the Sonoff (serial adapter, 3.3 V logic).

### Original wiring

![Original Rocky wiring](docs/rocky-original-schematic.svg)

In the original machine, the brown supply conductor goes through the main switch (IG) and then the start push-button (PS) before reaching the motor's black wire (the common of the windings). The blue supply conductor goes directly to the motor's blue wire and to the start capacitor (C), which feeds the red wire (start winding). The motor frame is earthed through the green/yellow wire.

The schematics use colour names only. The Rancilio diagram labels them with Italian letters (`M` brown, `B` blue, `N` black, `R` red, `GV` green/yellow); its legend is on the page before the diagram. The 110 V variant uses white instead of blue on the supply side.

### Modified wiring

![Rocky with Sonoff Mini](docs/rocky-sonoff-schematic.svg)

| From | To |
|---|---|
| Supply brown conductor, after the main switch IG | Sonoff **L** |
| Supply blue conductor | Sonoff **N**, and still to the motor's blue wire and capacitor (as before) |
| Sonoff **O** (relay output) | Motor black wire (the wire that previously came from PS) |
| Push-button PS (both contacts) | Sonoff **S1** and **S2** |
| Earth (green/yellow) | Unchanged |

Because the motor is just a load across the two supply conductors, it does not matter which of them is called "live" at the socket; the relay interrupts whichever one passes through IG.

Check terminal names against the silkscreen on your Sonoff and its datasheet; the diagram is simplified.

### The finished modification

![Sonoff Mini installed inside the Rocky](docs/rocky-mod.jpg)

The Sonoff Mini (white box, bottom left) sits next to the motor capacitor. The original push-button on the front of the machine is wired to its S1/S2 terminals, and its relay output feeds the grinder motor through the existing rocker switch wiring.

The modification is **fully reversible**: no wires are cut or replaced, only existing connections are rewired. To restore the original behaviour, remove the Sonoff and reconnect the push-button and the motor feed as in the original wiring above.

> **Warning: check whether your switch input is dry or live.** The Sonoff Mini's S1/S2 input is a *dry contact*: it only senses a closed or open loop, so a plain push-button can be connected to it. Some other Sonoff devices (for example the Sonoff Dual) use a *live* switch input: S1 is fed from the mains live wire. Connecting the push-button to a live input puts mains voltage on the button wiring, and a Dual-type device would also need different firmware pins. Before wiring, read the datasheet of your exact device and measure with a multimeter, with the grinder unplugged for wiring and only measured by someone qualified, that the switch terminals carry no mains voltage. If the input is live, do not reuse the original button wiring without proper insulation and a qualified review.

### Safety

- This work involves mains voltage. Unplug the grinder before opening it. If you are not qualified to do this, do not do it.
- Do not run the grinder with the cover off while it is plugged in.
- Check the motor's rating plate against the Sonoff Mini's relay rating, and keep in mind that a motor draws a higher current at start-up than when running.
- Keep earth connected. Mount the Sonoff so it cannot touch the motor or the burr area, and insulate every connection.
- Flashing and any other low-voltage work on the Sonoff must be done with the Sonoff disconnected from the mains.

## Software

The firmware is the single sketch [`rocky.ino`](rocky.ino).

### Libraries

- [WiFiManager](https://github.com/tzapu/WiFiManager)
- ArduinoOTA, ESP8266WebServer, EEPROM (included with the ESP8266 Arduino core)

### Build and flash

With the [Arduino IDE](https://www.arduino.cc/en/software) or `arduino-cli`:

```bash
arduino-cli compile --fqbn esp8266:esp8266:generic rocky.ino
arduino-cli upload  --fqbn esp8266:esp8266:generic -p <serial-port> rocky.ino
```

Put the Sonoff in flash mode (GPIO0 low during power-up) for the first flash. Later updates can go over WiFi (OTA).

### Pin configuration

Pins are set near the top of `rocky.ino`:

```cpp
// Sonoff Mini
#define BUTTON_PIN 4
#define RELAY_PIN 12
```

A commented-out block holds the values for a Wemos D1 mini, handy for bench testing. Serial debug output (230400 baud) is controlled by `#define DEBUG_SERIAL` at the top of the file.

### First start and WiFi

1. Power the device. If it has no stored WiFi network, it opens an access point named **`ESP8266-Rocky`** (password in the sketch, `autoConnect(...)` call; change it before deploying).
2. Connect to it with a phone or laptop. A captive portal opens; choose your network and enter the password.
3. The portal times out after 180 s. The device then carries on without WiFi, and the button still works.

Find the device's IP address in your router's client list.

### Configuring the grind time

There is no HTML page; the settings interface is a single JSON endpoint:

```bash
# show current state
curl http://<device-ip>/
# {"time": 24000, "lastDownMillis": 0, "lastUpMillis": 0, "grindStop": 0}

# set the grind time to 18.5 seconds
curl "http://<device-ip>/?time=18500"
```

- `time` is in milliseconds, valid range 1 to 60000 (`MAX_GRIND_TIME`). Out-of-range or non-numeric values get a `400` response and are not stored.
- The value is saved in EEPROM (flash) and loaded at boot. An unset or invalid stored value falls back to the 24 s default.
- The other fields in the response (`lastDownMillis`, `lastUpMillis`, `grindStop`) are `millis()` timestamps, useful for debugging.

There is no authentication. Keep the device on a trusted network.

## Hardware status

The sketch builds for both ESP8266 (Sonoff Mini: GPIO4 = switch, GPIO12 = relay) and ESP32 via `#if defined(ESP32)` (`WebServer`, AP `ESP32-Rocky`). The ESP32 pins in the sketch (button 4, relay 2) are placeholders: set them to your board's GPIOs, e.g. for the Sonoff Mini R4. Untested on hardware.

## Troubleshooting

| Symptom | Check |
|---|---|
| Button does nothing | Is PS wired to S1/S2? Open the serial monitor and look for `Button down` messages |
| Motor starts but never stops | Is the button stuck or held? The auto-stop waits for the button to be released |
| No WiFi portal | The device only opens it when no network is stored or the stored network is unreachable |
| Time resets after a reboot | A rejected value (out of range) is not stored; check the `400` response |

## License

Apache License 2.0, see [LICENSE](LICENSE).
