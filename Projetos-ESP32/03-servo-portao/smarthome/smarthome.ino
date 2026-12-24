// Experimento 03: central SmartHome — iluminação (LED GPIO 23) + portão experimental (servo SG90 GPIO 18).
// Acesso: http://esp32-led.local ou pelo IP. Gravação: USB (recuperação) ou OTA autenticado na rede local.
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include "secrets.h"  // WIFI_SSID, WIFI_PASS, OTA_PASS (arquivo local, fora do git)
#include "page.h"

// ---------- Iluminação ----------
const int LED_PIN = 23;
const int MIN_MS = 100, MAX_MS = 2000;
enum Mode { OFF, ON, BLINK };
Mode mode = OFF;
int blinkMs = 1000;  // tempo aceso = tempo apagado
bool ledOn = false;
unsigned long lastToggle = 0;

// ---------- Portão (servo) ----------
// Segurança: o servo começa DESATIVADO (GPIO 18 em LOW, sem pulsos). Só se move depois de /api/gate/arm?on=1.
// Toda reinicialização (inclusive OTA) volta para desativado.
const bool SERVO_ENABLED = false;  // servo desconectado da bancada: true só quando for religado
const int SERVO_PIN = 18;
const int SERVO_HZ = 50, SERVO_BITS = 16;                 // período de 20 ms
const int SERVO_US_0 = 500, SERVO_US_180 = 2400;          // calibração típica do SG90
const int GATE_MIN = 45, GATE_MAX = 135, GATE_START = 90; // limites do 1º teste, sem carga
const int DPS_MIN = 10, DPS_MAX = 90;                     // velocidade em graus por segundo
bool servoArmed = false;
int gateTarget = GATE_START;  // ângulo pedido
float gateAngle = GATE_START; // ângulo comandado agora (sem sensor: não é posição confirmada)
int gateDps = 30;
unsigned long lastMove = 0;

WebServer server(80);

void setLed(bool on) {
  ledOn = on;
  digitalWrite(LED_PIN, on ? HIGH : LOW);
}

void writeServo(float deg) {
  float us = SERVO_US_0 + (SERVO_US_180 - SERVO_US_0) * deg / 180.0f;
  ledcWrite(SERVO_PIN, (uint32_t)(us * ((1UL << SERVO_BITS) - 1) / 20000.0f));
}

void armServo(bool on) {
  if (on == servoArmed) return;
  servoArmed = on;
  gateTarget = lroundf(gateAngle);
  if (on) {
    ledcAttach(SERVO_PIN, SERVO_HZ, SERVO_BITS);
    writeServo(gateAngle);
    lastMove = millis();
  } else {
    ledcDetach(SERVO_PIN);
    pinMode(SERVO_PIN, OUTPUT);
    digitalWrite(SERVO_PIN, LOW);
  }
  Serial.printf("Servo %s\n", on ? "ATIVADO" : "desativado");
}

// Lê argumento inteiro; recusa texto vazio ou não numérico (evita "abc" virar 0).
bool intArg(const char* name, int& out) {
  String v = server.arg(name);
  if (v.isEmpty() || v == "-") return false;
  for (unsigned int i = 0; i < v.length(); i++)
    if (!isDigit(v[i]) && !(i == 0 && v[i] == '-')) return false;
  out = v.toInt();
  return true;
}

const char* modeName() {
  return mode == ON ? "on" : mode == BLINK ? "blink" : "off";
}

void sendState() {
  char json[280];
  snprintf(json, sizeof json,
           "{\"mode\":\"%s\",\"led\":%s,\"ms\":%d,"
           "\"gate\":{\"armed\":%s,\"target\":%d,\"angle\":%ld,\"dps\":%d,\"min\":%d,\"max\":%d},"
           "\"rssi\":%d,\"uptime\":%lu,\"ip\":\"%s\"}",
           modeName(), ledOn ? "true" : "false", blinkMs, servoArmed ? "true" : "false", gateTarget,
           lroundf(gateAngle), gateDps, GATE_MIN, GATE_MAX, WiFi.RSSI(), millis() / 1000,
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

void handleGate() {
  if (!servoArmed) { server.send(409, "text/plain", "servo desativado: ative antes de mover"); return; }
  String a = server.arg("a");
  int deg;
  if (a == "open") gateTarget = GATE_MAX;
  else if (a == "close") gateTarget = GATE_MIN;
  else if (a == "stop") gateTarget = lroundf(gateAngle);
  else if (intArg("deg", deg)) gateTarget = constrain(deg, GATE_MIN, GATE_MAX);
  else { server.send(400, "text/plain", "use a=open|close|stop ou deg=45..135"); return; }
  Serial.printf("Portao: alvo %d graus\n", gateTarget);
  sendState();
}

void handleGateSpeed() {
  int v;
  if (!intArg("dps", v)) { server.send(400, "text/plain", "use dps=10..90"); return; }
  gateDps = constrain(v, DPS_MIN, DPS_MAX);
  Serial.printf("Portao: velocidade %d graus/s\n", gateDps);
  sendState();
}

void handleArm() {
  String on = server.arg("on");
  if (on == "1" && !SERVO_ENABLED) { server.send(409, "text/plain", "servo desativado no firmware"); return; }
  if (on == "1") armServo(true);
  else if (on == "0") armServo(false);
  else { server.send(400, "text/plain", "use on=1 ou on=0"); return; }
  sendState();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  setLed(false);
  pinMode(SERVO_PIN, OUTPUT);
  digitalWrite(SERVO_PIN, LOW);  // servo desativado até comando explícito

  WiFi.mode(WIFI_STA);
  WiFi.setHostname("esp32-led");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Conectando ao Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    setLed(!ledOn);  // pisca rápido enquanto conecta
    delay(150);
    Serial.print('.');
  }
  setLed(false);
  Serial.printf("\nConectado! Rede: %s | IP: %s | Sinal: %d dBm\n", WiFi.SSID().c_str(),
                WiFi.localIP().toString().c_str(), WiFi.RSSI());

  MDNS.begin("esp32-led");
  ArduinoOTA.setHostname("esp32-led");
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([] { armServo(false); });  // nunca gravar com o servo ativo
  ArduinoOTA.begin();

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/mode", HTTP_POST, handleMode);
  server.on("/api/speed", HTTP_POST, handleSpeed);
  server.on("/api/gate", HTTP_POST, handleGate);
  server.on("/api/gate/speed", HTTP_POST, handleGateSpeed);
  server.on("/api/gate/arm", HTTP_POST, handleArm);
  server.onNotFound([] { server.send(404, "text/plain", "nao encontrado"); });
  server.begin();
  MDNS.addService("http", "tcp", 80);
  Serial.println("SmartHome pronto: http://esp32-led.local (servo desativado)");
}

void loop() {
  server.handleClient();
  ArduinoOTA.handle();
  unsigned long now = millis();
  if (mode == BLINK && now - lastToggle >= (unsigned long)blinkMs) {
    lastToggle = now;
    setLed(!ledOn);
  }
  // Movimento suave pelo tempo real decorrido: velocidade não depende do ritmo do loop.
  if (servoArmed) {
    float maxStep = gateDps * (now - lastMove) / 1000.0f;
    lastMove = now;
    float diff = gateTarget - gateAngle;
    if (diff != 0) {
      gateAngle = fabsf(diff) <= maxStep ? gateTarget : gateAngle + (diff > 0 ? maxStep : -maxStep);
      writeServo(gateAngle);
    }
  }
}
