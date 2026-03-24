#pragma once

// Wi-Fi credentials are configured via the HomeSpan setup AP on first boot.
// Connect to the "HomeSpan-Setup" Wi-Fi network (password: homespan) and
// visit http://192.168.4.1 to enter your Wi-Fi details. They are saved to
// flash and reused on every subsequent boot.

// HomeKit setup code can be 8 digits or the display form XXX-XX-XXX.
#define HOMEKIT_SETUP_CODE "46637726"

// Friendly name shown in HomeKit.
#define HOMEKIT_DEVICE_NAME "Home Temperature"

// DHT11 data pin (GPIO).
#define DHT_PIN 4

// LED diagnostic pin (GPIO). Connect an LED with resistor to test board output.
#define LIGHT_PIN 18
