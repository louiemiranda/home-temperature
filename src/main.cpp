#include <Arduino.h>
#include <DHTesp.h>
#include <HomeSpan.h>
#include <WiFi.h>
#include <time.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

namespace {
constexpr unsigned long READ_INTERVAL_MS = 15000;
constexpr unsigned long LED_BLINK_OK_MS = 1000;
constexpr unsigned long LED_BLINK_ERROR_MS = 200;
constexpr float MIN_VALID_TEMP_C = -40.0f;
constexpr float MAX_VALID_TEMP_C = 125.0f;
constexpr time_t MIN_VALID_EPOCH = 1700000000;
constexpr const char* PRIMARY_NTP_SERVER = "pool.ntp.org";
constexpr const char* SECONDARY_NTP_SERVER = "time.nist.gov";

bool timeSyncStarted = false;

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

bool hasValidTime() {
  time_t now = time(nullptr);
  return now >= MIN_VALID_EPOCH;
}

void ensureTimeSyncStarted() {
  if (timeSyncStarted || WiFi.status() != WL_CONNECTED) {
    return;
  }

  configTime(0, 0, PRIMARY_NTP_SERVER, SECONDARY_NTP_SERVER);
  timeSyncStarted = true;
  Serial.println("Wi-Fi connected. Started NTP time sync (UTC).");
}

void buildTimestamp(char* buffer, size_t bufferSize) {
  if (!hasValidTime()) {
    snprintf(buffer, bufferSize, "uptime=%lus", millis() / 1000UL);
    return;
  }

  time_t now = time(nullptr);
  struct tm timeInfo;
  gmtime_r(&now, &timeInfo);
  strftime(buffer, bufferSize, "%Y-%m-%d %H:%M:%S UTC", &timeInfo);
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
unsigned long lastLedToggleAtMs = 0;
bool ledIsOn = false;
bool lastReadSucceeded = false;
bool lastReadStateKnown = false;
bool previousReadSucceeded = false;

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

  Serial.printf("Config: DHT11 on GPIO %d (board label D4)\n", DHT_PIN);
  Serial.printf("Config: LED diagnostic pin on GPIO %d\n", LIGHT_PIN);
  Serial.printf("Pin map: DHT DATA -> GPIO %d, LED -> GPIO %d\n", DHT_PIN, LIGHT_PIN);

  pinMode(LIGHT_PIN, OUTPUT);
  digitalWrite(LIGHT_PIN, LOW);

  if (LIGHT_PIN == DHT_PIN) {
    Serial.println("Warning: LIGHT_PIN and DHT_PIN are identical. Use different pins.");
  }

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
  ensureTimeSyncStarted();

  const unsigned long now = millis();

  const unsigned long blinkInterval = lastReadSucceeded ? LED_BLINK_OK_MS : LED_BLINK_ERROR_MS;
  if (now - lastLedToggleAtMs >= blinkInterval) {
    lastLedToggleAtMs = now;
    ledIsOn = !ledIsOn;
    digitalWrite(LIGHT_PIN, ledIsOn ? HIGH : LOW);
  }

  if (!lastReadStateKnown || previousReadSucceeded != lastReadSucceeded) {
    lastReadStateKnown = true;
    previousReadSucceeded = lastReadSucceeded;
    if (lastReadSucceeded) {
      Serial.printf("LED mode on GPIO %d: slow blink (%lums) - sensor read OK\n", LIGHT_PIN, LED_BLINK_OK_MS);
    } else {
      Serial.printf("LED mode on GPIO %d: fast blink (%lums) - sensor read FAILED\n", LIGHT_PIN, LED_BLINK_ERROR_MS);
    }
  }

  if (now - lastReadAtMs < READ_INTERVAL_MS) {
    return;
  }
  lastReadAtMs = now;

  // Core 3.x can reject digitalWrite on pins that are not explicitly OUTPUT.
  // Prime the DHT line before each transaction so the library handshake succeeds.
  pinMode(DHT_PIN, OUTPUT);
  digitalWrite(DHT_PIN, HIGH);
  delay(1);

  TempAndHumidity reading = dht.getTempAndHumidity();

  if (isnan(reading.temperature) || isnan(reading.humidity)) {
    delay(250);
    reading = dht.getTempAndHumidity();
  }

  if (isnan(reading.temperature) || isnan(reading.humidity)) {
    lastReadSucceeded = false;
    Serial.printf("Failed to read DHT11 on GPIO %d (D4). Check DATA wire and pull-up resistor.\n", DHT_PIN);
    return;
  }

  if (reading.temperature < MIN_VALID_TEMP_C || reading.temperature > MAX_VALID_TEMP_C) {
    lastReadSucceeded = false;
    Serial.printf("Ignored out-of-range temperature reading: %.2f C\n", reading.temperature);
    return;
  }

  lastReadSucceeded = true;
  temperatureService->updateTemperature(reading.temperature);

  char timestamp[32];
  buildTimestamp(timestamp, sizeof(timestamp));
  Serial.printf("[%s] Read OK: %.2f C, %.1f %%RH\n", timestamp, reading.temperature, reading.humidity);
}
