// Experimento 05: central SmartHome — RGB por relé (GPIO 25) + LED (GPIO 23) + servo (GPIO 18) + Modo Dança.
// Acesso: http://esp32-led.local ou pelo IP. Gravação: USB (recuperação) ou OTA autenticado na rede local.
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <esp_timer.h>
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
const bool SERVO_ENABLED = true;  // false = trava total, para quando o servo estiver fora da bancada
const int SERVO_PIN = 18;                                 // único PWM (LEDC) do projeto: LED e relé são saídas digitais
const int SERVO_HZ = 50, SERVO_BITS = 16;                 // período de 20 ms
const int SERVO_US_0 = 500, SERVO_US_180 = 2400;          // calibração típica do SG90
const int GATE_MIN = 45, GATE_MAX = 135;                  // faixa inicial; ampliar só após validação física
const int GATE_CENTER = (GATE_MIN + GATE_MAX) / 2, GATE_START = GATE_CENTER;
const int DPS_MIN = 10, DPS_MAX = 90;                     // velocidade em graus por segundo
bool servoArmed = false;
int gateTarget = GATE_START;  // ângulo pedido
float gateAngle = GATE_START; // ângulo comandado agora (sem sensor: não é posição confirmada)
int gateDps = 30;
unsigned long lastMove = 0;

// ---------- Iluminação RGB (relé em paralelo com o botão da controladora) ----------
const int RELAY_PIN = 25;            // DAC1/ADC2: livre neste projeto e não é pino de boot
const int RELAY_ON_LEVEL = HIGH;     // HIGH satura o 2N2222A, que leva IN ao GND; LOW solta IN e desliga o relé
const int RELAY_PULSE_MS = 200;      // duração do "aperto"
const int RELAY_LOCK_MS = 500;       // intervalo mínimo entre o início de dois apertos
static_assert(GPIO_IS_VALID_OUTPUT_GPIO(RELAY_PIN), "RELAY_PIN nao funciona como saida");
static_assert(RELAY_PIN != LED_PIN && RELAY_PIN != SERVO_PIN, "RELAY_PIN ja esta em uso");
static_assert(RELAY_LOCK_MS > RELAY_PULSE_MS, "a trava precisa ser maior que o pulso");
esp_timer_handle_t relayTimer = nullptr;
unsigned long relayStart = 0;
unsigned long relayCount = 0;        // pulsos executados desde que ligou
volatile unsigned long relayEnd = 0;
volatile bool relayEnded = false;    // avisa o loop para registrar o fim do pulso

// ---------- Modo Dança ----------
// Relógio único: danceClock avança em ciclos e servo, LED e relé calculam sua fase a partir dele.
const int DANCE_HALF_MS = 2100;         // meio ciclo a 100%; acima de RELAY_DANCE_MIN_MS para todo pulso cair no compasso
const int RELAY_DANCE_MIN_MS = 2000;    // intervalo mínimo entre pulsos do relé na dança
static_assert(DANCE_HALF_MS > RELAY_DANCE_MIN_MS, "meio ciclo menor que o intervalo minimo do rele");
static_assert(3.1416f * (GATE_MAX - GATE_MIN) / 2 * 1000 / DANCE_HALF_MS <= DPS_MAX, "danca pede mais que DPS_MAX do servo");
const unsigned long MAX_DT_MS = 100;    // se a rede travar o loop, retoma de onde parou em vez de dar um salto
bool dancing = false;                   // sempre falso após reiniciar
int danceSpeed = 50;                    // velocidade geral, %
int danceAmp = 20;                      // graus para cada lado do centro
int danceServo = 100;                   // velocidade do servo, % do ciclo
int danceLed = 4;                       // piscadas por ciclo
int danceRelay = 2;                     // um pulso a cada N meios ciclos
int useServo = 1, useLed = 1, useRelay = 1;
struct DanceParam { const char* name; int* value; int lo, hi; };
const DanceParam DANCE_PARAMS[] = {
  {"speed", &danceSpeed, 1, 100}, {"amp", &danceAmp, 5, (GATE_MAX - GATE_MIN) / 2}, {"servo", &danceServo, 25, 100},
  {"led", &danceLed, 1, 10},      {"relay", &danceRelay, 1, 8},
  {"useServo", &useServo, 0, 1},  {"useLed", &useLed, 0, 1},   {"useRelay", &useRelay, 0, 1},
};
double danceClock = 0;                  // ciclos desde o início
long danceTick = -1;                    // último compasso do relé já tratado
unsigned long lastDance = 0;

WebServer server(80);

void setLed(bool on) {
  ledOn = on;
  digitalWrite(LED_PIN, on ? HIGH : LOW);
}

void relayWrite(bool on) {
  gpio_set_level((gpio_num_t)RELAY_PIN, on ? RELAY_ON_LEVEL : !RELAY_ON_LEVEL);
}

// Nível lido no próprio pino, não o último valor escrito.
const char* relayLevel() {
  return digitalRead(RELAY_PIN) ? "HIGH" : "LOW";
}

// Roda na tarefa do esp_timer: solta o botão no tempo certo mesmo se o loop travar em rede ou OTA.
void relayRelease(void*) {
  relayWrite(false);
  relayEnd = millis();
  relayEnded = true;
}

void setupRelay() {
  relayWrite(false);  // nível antes do modo: digitalWrite() é ignorado antes de pinMode()
  pinMode(RELAY_PIN, OUTPUT);
  esp_timer_create_args_t args = {};
  args.callback = relayRelease;
  args.name = "rele";
  if (esp_timer_create(&args, &relayTimer) != ESP_OK) relayTimer = nullptr;
}

// Um aperto de RELAY_PULSE_MS. O desligamento é agendado antes de ligar: sem timer, o relé não aciona.
bool relayPress() {
  if (!relayTimer || esp_timer_start_once(relayTimer, RELAY_PULSE_MS * 1000ULL) != ESP_OK) return false;
  relayWrite(true);
  relayStart = millis();
  relayCount++;
  Serial.printf("[%lu ms] Rele: acionado (#%lu) | GPIO %d = %s\n", relayStart, relayCount, RELAY_PIN, relayLevel());
  return true;
}

// Recusa um comando: avisa o app e registra no monitor serial.
void reject(int code, const char* msg) {
  Serial.printf("ERRO %d em %s: %s\n", code, server.uri().c_str(), msg);
  server.send(code, "text/plain", msg);
}

void writeServo(float deg) {
  float us = SERVO_US_0 + (SERVO_US_180 - SERVO_US_0) * deg / 180.0f;
  ledcWrite(SERVO_PIN, (uint32_t)(us * ((1UL << SERVO_BITS) - 1) / 20000.0f));
}

void armServo(bool on) {
  if (on == servoArmed) return;
  gateTarget = lroundf(gateAngle);
  if (on) {
    if (!ledcAttach(SERVO_PIN, SERVO_HZ, SERVO_BITS)) return;  // continua desativado; handleArm informa o erro
    writeServo(gateAngle);
    lastMove = millis();
  } else {
    ledcDetach(SERVO_PIN);
    pinMode(SERVO_PIN, OUTPUT);
    digitalWrite(SERVO_PIN, LOW);
  }
  servoArmed = on;
  Serial.printf("Servo %s (angulo comandado: %d graus)\n", on ? "ATIVADO" : "desativado", gateTarget);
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
  char dance[200];
  int n = snprintf(dance, sizeof dance, "{\"on\":%s,\"half\":%d", dancing ? "true" : "false", DANCE_HALF_MS);
  for (const DanceParam& p : DANCE_PARAMS) n += snprintf(dance + n, sizeof dance - n, ",\"%s\":%d", p.name, *p.value);
  char json[600];
  snprintf(json, sizeof json,
           "{\"mode\":\"%s\",\"led\":%s,\"ms\":%d,"
           "\"gate\":{\"armed\":%s,\"target\":%d,\"angle\":%ld,\"dps\":%d,\"min\":%d,\"max\":%d},"
           "\"rgb\":{\"count\":%lu,\"lock\":%d},\"dance\":%s},"
           "\"rssi\":%d,\"uptime\":%lu,\"ip\":\"%s\"}",
           modeName(), ledOn ? "true" : "false", blinkMs, servoArmed ? "true" : "false", gateTarget,
           lroundf(gateAngle), gateDps, GATE_MIN, GATE_MAX, relayCount, RELAY_LOCK_MS, dance, WiFi.RSSI(), millis() / 1000,
           WiFi.localIP().toString().c_str());
  server.send(200, "application/json", json);
}

void stopDance() {
  if (!dancing) return;
  dancing = false;
  if (esp_timer_stop(relayTimer) == ESP_OK) relayRelease(nullptr);  // havia pulso em andamento: solta já
  if (useLed) { mode = OFF; setLed(false); }
  if (useServo) gateTarget = GATE_CENTER;  // volta na velocidade normal do servo
  Serial.println("Danca: parada");
}

void handleDance() {
  String on = server.arg("on");
  if (on == "0") { stopDance(); sendState(); return; }  // Parar vem antes de qualquer validação
  int v;
  for (const DanceParam& p : DANCE_PARAMS)
    if (server.hasArg(p.name) && (!intArg(p.name, v) || v < p.lo || v > p.hi)) { reject(400, "parametro da danca fora da faixa"); return; }
  if (!on.isEmpty() && on != "1") { reject(400, "use on=1 ou on=0"); return; }
  bool hadLed = useLed;
  for (const DanceParam& p : DANCE_PARAMS)
    if (server.hasArg(p.name)) { intArg(p.name, *p.value); Serial.printf("Danca: %s = %d\n", p.name, *p.value); }
  if (dancing && hadLed && !useLed) { mode = OFF; setLed(false); }
  if (dancing && server.hasArg("relay")) danceTick = (long)(danceClock * 2 / danceRelay);  // trocar o intervalo não dispara pulso
  if (on == "1" && !dancing) {
    if (useServo && !SERVO_ENABLED) { reject(409, "servo desativado no firmware"); return; }
    if (useServo) {
      armServo(true);
      if (!servoArmed) { reject(500, "falha ao iniciar o PWM do servo"); return; }
    }
    danceClock = 0;
    danceTick = -1;
    lastDance = millis();
    dancing = true;
    Serial.println("Danca: iniciada");
  }
  sendState();
}

void handleMode() {
  String m = server.arg("m");
  if (m == "on") { mode = ON; setLed(true); }
  else if (m == "off") { mode = OFF; setLed(false); }
  else if (m == "blink") { mode = BLINK; lastToggle = millis(); setLed(true); }
  else { reject(400, "m deve ser on, off ou blink"); return; }
  if (dancing) useLed = 0;  // comando manual assume o LED
  Serial.printf("Modo: %s\n", modeName());
  sendState();
}

void handleSpeed() {
  if (!server.hasArg("ms")) { reject(400, "falta ms"); return; }
  blinkMs = constrain(server.arg("ms").toInt(), MIN_MS, MAX_MS);
  Serial.printf("Intervalo: %d ms\n", blinkMs);
  sendState();
}

void handleGate() {
  if (!servoArmed) { reject(409, "servo desativado: ative antes de mover"); return; }
  String a = server.arg("a");
  int deg;
  if (a == "open") gateTarget = GATE_MAX;
  else if (a == "close") gateTarget = GATE_MIN;
  else if (a == "stop") gateTarget = lroundf(gateAngle);
  else if (intArg("deg", deg)) gateTarget = constrain(deg, GATE_MIN, GATE_MAX);
  else { reject(400, "use a=open|close|stop ou deg=45..135"); return; }
  if (dancing) useServo = 0;  // comando manual assume o servo
  Serial.printf("Portao: comando %s, de %ld para %d graus\n", a.isEmpty() ? "posicao" : a.c_str(), lroundf(gateAngle), gateTarget);
  sendState();
}

void handleGateSpeed() {
  int v;
  if (!intArg("dps", v)) { reject(400, "use dps=10..90"); return; }
  gateDps = constrain(v, DPS_MIN, DPS_MAX);
  Serial.printf("Portao: velocidade %d graus/s\n", gateDps);
  sendState();
}

void handleArm() {
  String on = server.arg("on");
  if (on == "1" && !SERVO_ENABLED) { reject(409, "servo desativado no firmware"); return; }
  if (on == "1") armServo(true);
  else if (on == "0") armServo(false);
  else { reject(400, "use on=1 ou on=0"); return; }
  if (on == "1" && !servoArmed) { reject(500, "falha ao iniciar o PWM do servo"); return; }
  sendState();
}

void handleRgb() {
  if (relayCount && millis() - relayStart < (unsigned long)RELAY_LOCK_MS) { reject(429, "aguarde: acionamento anterior muito recente"); return; }
  if (!relayPress()) { reject(500, "falha no temporizador do rele"); return; }
  sendState();
}

void setup() {
  setupRelay();  // primeiro de tudo: relé desligado antes do Wi-Fi
  Serial.begin(115200);
  Serial.printf("Rele: GPIO %d desligado (nivel %s)\n", RELAY_PIN, relayLevel());
  Serial.printf("Motivo do reinicio: %d (1 = energia ou botao EN)\n", esp_reset_reason());
  if (esp_reset_reason() == ESP_RST_BROWNOUT) Serial.println("ERRO: reiniciou por queda de tensao; confira a fonte do servo");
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
  ArduinoOTA.onStart([] { stopDance(); armServo(false); });  // nunca gravar com o servo ativo
  ArduinoOTA.begin();

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/mode", HTTP_POST, handleMode);
  server.on("/api/speed", HTTP_POST, handleSpeed);
  server.on("/api/gate", HTTP_POST, handleGate);
  server.on("/api/gate/speed", HTTP_POST, handleGateSpeed);
  server.on("/api/gate/arm", HTTP_POST, handleArm);
  server.on("/api/dance", HTTP_POST, handleDance);
  server.on("/api/rgb/press", HTTP_POST, handleRgb);
  server.onNotFound([] { server.send(404, "text/plain", "nao encontrado"); });
  server.begin();
  MDNS.addService("http", "tcp", 80);
  Serial.println("SmartHome pronto: http://esp32-led.local (servo desativado)");
}

void loop() {
  server.handleClient();
  ArduinoOTA.handle();
  unsigned long now = millis();
  if (relayEnded) {
    relayEnded = false;
    Serial.printf("[%lu ms] Rele: desligado apos %lu ms | GPIO %d = %s\n", relayEnd, relayEnd - relayStart, RELAY_PIN, relayLevel());
  }
  static bool wifiUp = true;
  if ((WiFi.status() == WL_CONNECTED) != wifiUp) {
    wifiUp = !wifiUp;
    Serial.printf("Wi-Fi %s | rele %s\n", wifiUp ? "reconectado" : "caiu, reconectando",
                  digitalRead(RELAY_PIN) == RELAY_ON_LEVEL ? "ACIONADO" : "desligado");
    if (!wifiUp) stopDance();  // sem rede o botão Parar não chega
  }
  if (dancing) {
    danceClock += min(now - lastDance, MAX_DT_MS) * danceSpeed / 100.0 / (2 * DANCE_HALF_MS);
    lastDance = now;
    if (useLed) {
      double phase = danceClock * danceLed;
      bool lit = phase - floor(phase) < 0.5;
      if (lit != ledOn) setLed(lit);
    }
    long tick = (long)(danceClock * 2 / danceRelay);
    if (tick != danceTick) {
      danceTick = tick;
      if (useRelay && (!relayCount || now - relayStart >= (unsigned long)RELAY_DANCE_MIN_MS) && !relayPress())
        Serial.println("ERRO: falha no temporizador do rele");
    }
  }
  bool danceMoves = dancing && useServo;
  if (mode == BLINK && !(dancing && useLed) && now - lastToggle >= (unsigned long)blinkMs) {
    lastToggle = now;
    setLed(!ledOn);
  }
  // Movimento suave pelo tempo real decorrido: velocidade não depende do ritmo do loop.
  // 20 ms = um período do PWM; atualizar mais rápido que isso não chega ao servo.
  if (servoArmed && now - lastMove >= 20) {
    float maxStep = (danceMoves ? DPS_MAX : gateDps) * min(now - lastMove, MAX_DT_MS) / 1000.0f;
    lastMove = now;
    float goal = gateTarget;
    if (danceMoves) {
      goal = GATE_CENTER + danceAmp * sin(2 * PI * danceClock * danceServo / 100.0);
      gateTarget = lroundf(goal);
    }
    float diff = goal - gateAngle;
    if (diff != 0) {
      gateAngle = fabsf(diff) <= maxStep ? goal : gateAngle + (diff > 0 ? maxStep : -maxStep);
      writeServo(gateAngle);
      if (!danceMoves && gateAngle == gateTarget) Serial.printf("Portao: angulo comandado chegou a %d graus\n", gateTarget);
    }
  }
}
