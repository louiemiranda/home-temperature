#include <Arduino.h>
#include <DHTesp.h>
#include <HomeSpan.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

namespace {
constexpr unsigned long READ_INTERVAL_MS = 15000;
constexpr float MIN_VALID_TEMP_C = -40.0f;
constexpr float MAX_VALID_TEMP_C = 125.0f;

bool sanitizePairingCode(const char* rawCode, char* sanitizedCode, size_t sanitizedSize) {
  size_t digitCount = 0;

  for (size_t index = 0; rawCode[index] != '\0'; ++index) {
    if (rawCode[index] < '0' || rawCode[index] > '9') {
      continue;
    }

    if (digitCount + 1 >= sanitizedSize) {
      return false;
    }

    sanitizedCode[digitCount++] = rawCode[index];
  }

  sanitizedCode[digitCount] = '\0';
  return digitCount == 8;
}
}

class HomeKitTemperatureSensor : public Service::TemperatureSensor {
 public:
  HomeKitTemperatureSensor(float initialTempC)
      : Service::TemperatureSensor() {
    currentTemp = new Characteristic::CurrentTemperature(initialTempC);
  }

  void updateTemperature(float tempC) {
    currentTemp->setVal(tempC);
  }

 private:
  Characteristic::CurrentTemperature* currentTemp;
};

DHTesp dht;
HomeKitTemperatureSensor* temperatureService = nullptr;
unsigned long lastReadAtMs = 0;

void setupAccessoryInformation() {
  new Service::AccessoryInformation();
  new Characteristic::Identify();
  new Characteristic::Name(HOMEKIT_DEVICE_NAME);
  new Characteristic::Manufacturer("jlxm.xyz");
  new Characteristic::Model("ESP32 Home Temperature Monitor");
  new Characteristic::SerialNumber("HTM-ESP32-001");
  new Characteristic::FirmwareRevision("1.0.0");
}

void setup() {
  Serial.begin(115200);
  delay(200);

  dht.setup(DHT_PIN, DHTesp::DHT11);

  char pairingCode[9];
  if (!sanitizePairingCode(HOMEKIT_SETUP_CODE, pairingCode, sizeof(pairingCode))) {
    Serial.printf("Invalid HomeKit setup code: %s\n", HOMEKIT_SETUP_CODE);
    Serial.println("Use 8 digits, with or without dashes.");
    while (true) {
      delay(1000);
    }
  }

  homeSpan.setStatusPin(2);
  homeSpan.enableAutoStartAP();
  homeSpan.setPairingCode(pairingCode);
  homeSpan.begin(Category::Sensors, HOMEKIT_DEVICE_NAME);

  new SpanAccessory();
  setupAccessoryInformation();
  temperatureService = new HomeKitTemperatureSensor(20.0f);

  Serial.println("Home temperature monitor started.");
}

void loop() {
  homeSpan.poll();

  const unsigned long now = millis();
  if (now - lastReadAtMs < READ_INTERVAL_MS) {
    return;
  }
  lastReadAtMs = now;

  TempAndHumidity reading = dht.getTempAndHumidity();

  if (isnan(reading.temperature)) {
    Serial.println("Failed to read temperature from DHT sensor.");
    return;
  }

  if (reading.temperature < MIN_VALID_TEMP_C || reading.temperature > MAX_VALID_TEMP_C) {
    Serial.printf("Ignored out-of-range temperature reading: %.2f C\n", reading.temperature);
    return;
  }

  temperatureService->updateTemperature(reading.temperature);
  Serial.printf("Temperature: %.2f C\n", reading.temperature);
}
