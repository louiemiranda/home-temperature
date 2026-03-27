# Home Temperature Monitor (ESP32 + HomeKit)

An ESP32-based home temperature monitor that reads DHT11 sensor data and publishes it to Apple HomeKit. Includes Wi-Fi provisioning via a captive portal, NTP-timestamped serial diagnostics, LED status indicators (slow blink = OK, fast blink = error), and pairing-code validation at startup.

## Features

- Reads room temperature from a DHT11 sensor on ESP32.
- Publishes the current temperature to Apple HomeKit.
- Logs timestamped temperature readings to serial monitor (UTC via NTP).
- Provisions Wi-Fi on first boot via a captive setup portal — no hardcoded credentials needed.
- Includes an optional LED diagnostic pin to quickly show sensor health.

## Hardware

- ESP32 dev board (tested with `esp32dev` profile)
- DHT11 temperature/humidity module (3-pin)
- 10k pull-up resistor (needed for bare 4-pin DHT11; many 3-pin modules already include it)
- Optional LED + 220R to 1k resistor (for diagnostic blink output)
- Jumper wires + USB cable

If using a bare 4-pin DHT11 sensor instead of a module, add a 10k pull-up resistor between VCC and DATA.

## Wiring (DHT11 -> ESP32)

For a 3-pin DHT11 module:

- `VCC` -> `3V3`
- `GND` -> `GND`
- `DATA` -> your configured `DHT_PIN` in `src/secrets.h`

If using a bare 4-pin DHT11 sensor instead of a module:

- `Pin 1 (VCC)` -> `3V3`
- `Pin 2 (DATA)` -> your configured `DHT_PIN`
- `Pin 3` -> not connected
- `Pin 4 (GND)` -> `GND`
- Add a `10k` pull-up resistor between `VCC` and `DATA`

Optional LED diagnostics:

- `LIGHT_PIN` -> resistor -> LED anode (+)
- LED cathode (-) -> `GND`

Both `DHT_PIN` and `LIGHT_PIN` are configurable in `src/secrets.h`.

## Project Structure

```text
.
├── .gitignore
├── platformio.ini
├── README.md
└── src
   ├── main.cpp
   └── secrets.example.h
```

## Setup

1. Install VS Code + PlatformIO extension.
2. Create your local secrets file:

	```bash
	cp src/secrets.example.h src/secrets.h
	```

3. Edit `src/secrets.h` with your HomeKit setup code and local pins (`DHT_PIN`, optional `LIGHT_PIN`).
4. Build and flash:

   ```bash
   pio run -t upload
   ```

5. **First-boot Wi-Fi setup**: On first boot the device creates a Wi-Fi network called `HomeSpan-Setup`.
   - Connect your phone or laptop to `HomeSpan-Setup` (password: `homespan`).
   - Open a browser and visit `http://192.168.4.1`.
   - Enter your home Wi-Fi SSID and password, then submit.
   - The device saves the credentials to flash and reboots into normal operation.
   - This step only needs to be done once — credentials survive future firmware updates.

6. Open serial monitor to confirm connection:

   ```bash
   pio device monitor
   ```

7. Confirm runtime diagnostics:
    - On successful reads, serial logs show: `[YYYY-MM-DD HH:MM:SS UTC] Temperature read OK: XX.XX C`
   - On read failures, serial logs identify the DHT pin and suggest wiring checks.
   - LED diagnostic behavior:
      - Fast blink: sensor read failing
      - Slow blink: sensor reads succeeding

## Build Notes

- `platformio.ini` uses the `pioarduino` ESP32 platform package because current HomeSpan requires newer Arduino-ESP32 core support.

## Troubleshooting

If build errors mention missing Python modules such as `littlefs` or `intelhex`, install them in your PlatformIO Python environment:

```bash
python3 -m pip install littlefs-python intelhex
```

If your system has multiple Python installs, use the one bundled with PlatformIO.

On macOS with Homebrew PlatformIO, if `pio` still fails with Python module errors, run commands via PlatformIO's bundled binary:

```bash
~/.platformio/penv/bin/pio run -e esp32dev
~/.platformio/penv/bin/pio run -e esp32dev -t upload
~/.platformio/penv/bin/pio device monitor
```

## HomeKit Pairing

- In Apple Home app, choose **Add Accessory**.
- Use the pairing code from `HOMEKIT_SETUP_CODE` in your local `src/secrets.h`.
- `HOMEKIT_SETUP_CODE` can be 8 digits (e.g. `12345678`) or the dashed form (e.g. `123-45-678`).
- The accessory name is set by `HOMEKIT_DEVICE_NAME`.
- After first-boot Wi-Fi provisioning (see Setup step 5), the `HomeSpan-Setup` access point will not appear on subsequent boots.
- To change Wi-Fi credentials later, erase flash with `pio run -t erase` and repeat the provisioning step.

## Publishing to GitHub

This repository is set up so your local secrets are ignored by git.

Before pushing:

1. Confirm `src/secrets.h` is not tracked.
2. Keep `src/secrets.example.h` generic for other users.
3. Update metadata in `src/main.cpp` (manufacturer/model/serial) if needed.

## License Strategy (Authorship + Open Collaboration)

If you want to stay clearly identified as the author while allowing improvements:

- Keep your copyright line in `LICENSE`.
- Add your name in the README author section.
- Require attribution in your chosen license.

Three good options are documented in `LICENSE-OPTIONS.md`.

## Author

Created by jlxm.xyz.
