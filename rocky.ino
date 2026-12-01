#define DEBUG_SERIAL

#ifdef DEBUG_SERIAL
#define DEBUG_PRINTF(...) Serial.printf(__VA_ARGS__)
#else
#define DEBUG_PRINTF(...)
#endif

#include <EEPROM.h> // Preferences is ESP32-only; ESP8266 core ships EEPROM
#define MAX_GRIND_TIME 60000L

#include <WiFiManager.h>
#include <ArduinoOTA.h>
#if defined(ESP32)
#include <WebServer.h>
#define AP_NAME "ESP32-Rocky"
// ESP32 dev board: adjust to your wiring
#define BUTTON_PIN 4
#define RELAY_PIN 2
#else
#include <ESP8266WebServer.h>
#define WebServer ESP8266WebServer
#define AP_NAME "ESP8266-Rocky"
// Wemos D1 mini: TEMP_INPUT_PIN = D2 = GPIO-04, RELAY_PIN = 2
//#define BUTTON_PIN 4
//#define RELAY_PIN LED_BUILTIN

// Sonoff Mini
#define BUTTON_PIN 4 // Basic uses GPIO-02
#define RELAY_PIN 12
#endif

byte button = HIGH;
byte relay = LOW;
unsigned long grindStop = 0L;
unsigned long lastUpMillis = 0L;
unsigned long lastDownMillis = 0L;
unsigned long grindTime = 24000L;

WebServer server(80);

void setup() {
#ifdef DEBUG_SERIAL
  Serial.begin(230400);
#endif

  EEPROM.begin(sizeof(grindTime));
  unsigned long saved;
  EEPROM.get(0, saved);
  if (saved > 0 && saved <= MAX_GRIND_TIME) grindTime = saved; // erased flash reads 0xFFFFFFFF -> keep default

  pinMode(BUTTON_PIN, INPUT);
  pinMode(RELAY_PIN, OUTPUT);
  relayOff();

  WiFiManager wifiManager;
  wifiManager.setConfigPortalTimeout(180);
  wifiManager.autoConnect(AP_NAME, "12345678");
  for (int n=0; n<10 && WiFi.status() != WL_CONNECTED; n++) {
    delay(1000);
  }

  DEBUG_PRINTF("Wifi status: %d\n", WiFi.status());
  ArduinoOTA.begin();
  server.on("/", printGrindTime);
  server.begin();
}

void loop() {
  ArduinoOTA.handle();
  server.handleClient();
  unsigned long now = millis();
  byte b = digitalRead(BUTTON_PIN);
  if (b != button) {
    button = b;
    if (now - 100 > max(lastUpMillis,lastDownMillis)) {
      if (b == LOW) {
        lastDownMillis = now;
        DEBUG_PRINTF("Button down at %ld\n", now);
        if (relay == LOW) {
          grindStop = now + grindTime;
          DEBUG_PRINTF("Start grind, time is %ld, finish at %ld\n", grindTime, grindStop);
          relayOn();
        } else {
          DEBUG_PRINTF("Button pressed while grinding, stopping.");
          relayOff();
        }
      } else {
        lastUpMillis = now;
        DEBUG_PRINTF("Button up at %ld\n", now);
        if (lastUpMillis - lastDownMillis > 2000L) {
          relayOff();
        } else {
          DEBUG_PRINTF("Button released (less than 2 sec)");
        }
      }
    }
  } else {
    if (relay == HIGH && now > grindStop && lastUpMillis > lastDownMillis) {
      DEBUG_PRINTF("Grinding done. Now: %ld, grindStop: %ld\n", now, grindStop);
      relayOff();
    }
  }
}

void printGrindTime() {
  if (server.hasArg("time")) {
    long t = server.arg("time").toInt();
    if (t <= 0 || t > MAX_GRIND_TIME) {
      server.send(400, "text/plain", "time must be 1.." + String(MAX_GRIND_TIME) + " ms");
      return;
    }
    grindTime = t;
    EEPROM.put(0, grindTime);
    EEPROM.commit();
  }
  char buffer[320];
  sprintf(buffer, "{\"time\": %ld, \"lastDownMillis\": %ld, \"lastUpMillis\": %ld, \"grindStop\": %ld}", grindTime, lastDownMillis, lastUpMillis, grindStop);
  server.send(200, "application/json", buffer);
}

void relayOn() {
  digitalWrite(RELAY_PIN, HIGH); // on
  relay = HIGH;
}


void relayOff() {
  digitalWrite(RELAY_PIN, LOW); // off
  relay = LOW;
}
