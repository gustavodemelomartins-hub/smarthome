// Experimento 02: LED no GPIO 23 controlado pelo navegador (Wi-Fi da casa).
// Acesso: http://esp32-led.local  ou pelo IP mostrado no monitor serial.
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include "secrets.h"  // WIFI_SSID, WIFI_PASS, OTA_PASS (arquivo local, fora do git)
#include "page.h"

const int LED_PIN = 23;
const int MIN_MS = 100, MAX_MS = 2000;

enum Mode { OFF, ON, BLINK };
Mode mode = OFF;
int blinkMs = 1000;  // tempo aceso = tempo apagado
bool ledOn = false;
unsigned long lastToggle = 0;

WebServer server(80);

void setLed(bool on) {
  ledOn = on;
  digitalWrite(LED_PIN, on ? HIGH : LOW);
}

const char* modeName() {
  return mode == ON ? "on" : mode == BLINK ? "blink" : "off";
}

void sendState() {
  char json[160];
  snprintf(json, sizeof json,
           "{\"mode\":\"%s\",\"led\":%s,\"ms\":%d,\"rssi\":%d,\"uptime\":%lu,\"ip\":\"%s\"}",
           modeName(), ledOn ? "true" : "false", blinkMs, WiFi.RSSI(), millis() / 1000,
           WiFi.localIP().toString().c_str());
  server.send(200, "application/json", json);
}

void handleMode() {
  String m = server.arg("m");
  if (m == "on") { mode = ON; setLed(true); }
  else if (m == "off") { mode = OFF; setLed(false); }
  else if (m == "blink") { mode = BLINK; lastToggle = millis(); setLed(true); }
  else { server.send(400, "text/plain", "m deve ser on, off ou blink"); return; }
  Serial.printf("Modo: %s\n", modeName());
  sendState();
}

void handleSpeed() {
  if (!server.hasArg("ms")) { server.send(400, "text/plain", "falta ms"); return; }
  blinkMs = constrain(server.arg("ms").toInt(), MIN_MS, MAX_MS);
  Serial.printf("Intervalo: %d ms\n", blinkMs);
  sendState();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  setLed(false);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("esp32-led");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Conectando ao Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    // Pisca rápido enquanto conecta, para dar retorno visual.
    setLed(!ledOn);
    delay(150);
    Serial.print('.');
  }
  setLed(false);
  Serial.printf("\nConectado! IP: %s\n", WiFi.localIP().toString().c_str());

  MDNS.begin("esp32-led");
  ArduinoOTA.setHostname("esp32-led");
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.begin();  // permite gravar próximos programas pelo Wi-Fi

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/mode", HTTP_POST, handleMode);
  server.on("/api/speed", HTTP_POST, handleSpeed);
  server.onNotFound([] { server.send(404, "text/plain", "nao encontrado"); });
  server.begin();
  MDNS.addService("http", "tcp", 80);
  Serial.println("Servidor web pronto: http://esp32-led.local");
}

void loop() {
  server.handleClient();
  ArduinoOTA.handle();
  if (mode == BLINK && millis() - lastToggle >= (unsigned long)blinkMs) {
    lastToggle = millis();
    setLed(!ledOn);
  }
}
