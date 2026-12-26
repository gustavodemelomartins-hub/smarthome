// Experimento 05: central SmartHome — RGB por relé (GPIO 25) + LED (GPIO 23) + servo (GPIO 18) + Modo Dança.
// Acesso: http://esp32-led.local ou pelo IP. Gravação: USB (recuperação) ou OTA autenticado na rede local.
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <esp_timer.h>
#include <Preferences.h>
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
const int DEFAULT_MIN = 45, DEFAULT_MAX = 135;            // faixa segura inicial; só a calibração manual amplia
const int MIN_SPAN = 10;                                  // distância mínima entre os limites
const int DPS_PER_PCT = 6;                                // 1% = 6 graus/s; em 100% vai direto, sem rampa
const int GENTLE_PCT = 5;                                 // calibração e retorno ao centro: sempre devagar
const int SERVO_EST_DPS = 400;                            // shortcut: sem sensor, a chegada é estimada (SG90 sem carga); medir se houver carga
int gateMin = DEFAULT_MIN, gateMax = DEFAULT_MAX;         // limites calibrados, salvos na flash
Preferences prefs;
bool servoArmed = false;
int gateTarget = (DEFAULT_MIN + DEFAULT_MAX) / 2;  // ângulo pedido
float gateAngle = gateTarget; // ângulo comandado agora (sem sensor: não é posição confirmada)
int gatePct = 5;              // velocidade, %
bool calib = false;           // calibração: único modo que passa dos limites, em passos de até 5 graus
bool gentle = false;          // movimento atual ignora gatePct e vai devagar
enum Sweep { NONE, ONCE, LOOP };
Sweep sweep = NONE;           // vai e volta entre os limites
int sweepStep = 0;
unsigned long cycles = 0;     // idas e voltas comandadas desde o início do teste ou da dança
unsigned long lastMove = 0, legStart = 0;
float legDist = 0;
int gateCenter() { return (gateMin + gateMax) / 2; }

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
// LED e relé calculam sua fase pelo mesmo relógio (danceClock). O servo tem ritmo próprio, para poder chegar à velocidade máxima.
const int DANCE_HALF_MS = 2100;         // meio ciclo a 100%; acima de RELAY_DANCE_MIN_MS para todo pulso cair no compasso
const int RELAY_DANCE_MIN_MS = 2000;    // intervalo mínimo entre pulsos do relé na dança
static_assert(DANCE_HALF_MS > RELAY_DANCE_MIN_MS, "meio ciclo menor que o intervalo minimo do rele");
const unsigned long MAX_DT_MS = 100;    // se a rede travar o loop, retoma de onde parou em vez de dar um salto
bool dancing = false;                   // sempre falso após reiniciar
int danceSpeed = 50;                    // velocidade geral, %
int danceAmp = 20;                      // graus para cada lado do centro
int danceServo = 10;                    // velocidade do servo, %; multiplicada pela geral
int danceLed = 4;                       // piscadas por ciclo
int danceRelay = 2;                     // um pulso a cada N meios ciclos
int useServo = 1, useLed = 1, useRelay = 1;
struct DanceParam { const char* name; int* value; int lo, hi; };
const DanceParam DANCE_PARAMS[] = {
  {"speed", &danceSpeed, 1, 100}, {"amp", &danceAmp, 5, 90}, {"servo", &danceServo, 1, 100},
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

// ---------- Movimento do servo ----------
void stopSweep() {
  sweep = NONE;
  gateTarget = lroundf(gateAngle);
}

void startLeg(int target) {
  legDist = fabsf(target - gateAngle);
  legStart = millis();
  gateTarget = target;
}

int sweepEnd(bool high) {
  bool dance = dancing && useServo;
  if (high) return dance ? min(gateMax, gateCenter() + danceAmp) : gateMax;
  return dance ? max(gateMin, gateCenter() - danceAmp) : gateMin;
}

void startSweep(Sweep kind) {
  sweep = kind;
  sweepStep = 0;
  cycles = 0;
  gentle = false;
  startLeg(sweepEnd(false));
}

void advanceSweep() {
  sweepStep++;
  if (sweep == ONCE && sweepStep >= 2) {
    if (sweepStep == 2) { cycles = 1; startLeg(gateCenter()); }
    else { sweep = NONE; Serial.println("Servo: curso calibrado concluido"); }
    return;
  }
  if (sweepStep % 2 == 0) cycles++;
  startLeg(sweepEnd(sweepStep % 2));
}

int movePct() {
  if (calib || gentle) return GENTLE_PCT;
  if (dancing && useServo) return max(1, danceServo * danceSpeed / 100);
  return gatePct;
}

void armServo(bool on) {
  if (on == servoArmed) return;
  sweep = NONE;
  calib = gentle = false;
  if (on) gateAngle = constrain(gateAngle, (float)gateMin, (float)gateMax);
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
  char json[800];
  snprintf(json, sizeof json,
           "{\"mode\":\"%s\",\"led\":%s,\"ms\":%d,"
           "\"gate\":{\"armed\":%s,\"target\":%d,\"angle\":%ld,\"pct\":%d,\"min\":%d,\"max\":%d,\"calib\":%s,\"sweep\":%d,\"cycles\":%lu},"
           "\"rgb\":{\"count\":%lu,\"lock\":%d},\"dance\":%s},"
           "\"rssi\":%d,\"uptime\":%lu,\"ip\":\"%s\"}",
           modeName(), ledOn ? "true" : "false", blinkMs, servoArmed ? "true" : "false", gateTarget,
           lroundf(gateAngle), gatePct, gateMin, gateMax, calib ? "true" : "false", sweep, cycles, relayCount, RELAY_LOCK_MS, dance, WiFi.RSSI(), millis() / 1000,
           WiFi.localIP().toString().c_str());
  server.send(200, "application/json", json);
}

void stopDance() {
  if (!dancing) return;
  dancing = false;
  if (esp_timer_stop(relayTimer) == ESP_OK) relayRelease(nullptr);  // havia pulso em andamento: solta já
  if (useLed) { mode = OFF; setLed(false); }
  if (useServo) { sweep = NONE; gentle = true; gateTarget = gateCenter(); }
  Serial.println("Danca: parada");
}

void handleDance() {
  String on = server.arg("on");
  if (on == "0") { stopDance(); sendState(); return; }  // Parar vem antes de qualquer validação
  int v;
  for (const DanceParam& p : DANCE_PARAMS)
    if (server.hasArg(p.name) && (!intArg(p.name, v) || v < p.lo || v > p.hi)) { reject(400, "parametro da danca fora da faixa"); return; }
  if (!on.isEmpty() && on != "1") { reject(400, "use on=1 ou on=0"); return; }
  if (calib && (on == "1" || (dancing && server.arg("useServo") == "1"))) { reject(409, "conclua a calibracao antes"); return; }
  bool hadLed = useLed, hadServo = useServo;
  for (const DanceParam& p : DANCE_PARAMS)
    if (server.hasArg(p.name)) { intArg(p.name, *p.value); Serial.printf("Danca: %s = %d\n", p.name, *p.value); }
  if (dancing && hadLed && !useLed) { mode = OFF; setLed(false); }
  if (dancing && hadServo && !useServo) stopSweep();
  if (dancing && server.hasArg("relay")) danceTick = (long)(danceClock * 2 / danceRelay);  // trocar o intervalo não dispara pulso
  if (on == "1" && !dancing) {
    if (useServo && !SERVO_ENABLED) { reject(409, "servo desativado no firmware"); return; }
    if (useServo) {
      armServo(true);
      if (!servoArmed) { reject(500, "falha ao iniciar o PWM do servo"); return; }
    }
    stopSweep();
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
  String a = server.arg("a");
  if (a == "halt") {  // corta o sinal: é o que para o servo mesmo quando ele já recebeu o destino final
    stopDance();
    armServo(false);
    Serial.println("Servo: PARADA IMEDIATA");
    sendState();
    return;
  }
  if (!servoArmed) { reject(409, "servo desativado: ative antes de mover"); return; }
  int deg, jog;
  bool isSweep = a == "sweep" || a == "loop";
  if (isSweep && calib) { reject(409, "conclua a calibracao antes"); return; }
  int target;
  if (isSweep) target = 0;
  else if (a == "open") target = gateMax;
  else if (a == "close") target = gateMin;
  else if (a == "center") target = gateCenter();
  else if (a == "stop") target = lroundf(gateAngle);
  else if (intArg("deg", deg)) target = constrain(deg, gateMin, gateMax);
  else if (intArg("jog", jog) && abs(jog) >= 1 && abs(jog) <= 5) {
    if (!calib) { reject(409, "entre na calibracao antes"); return; }
    target = constrain((int)lroundf(gateAngle) + jog, 0, 180);  // a partir de onde está: toques rápidos não se acumulam
  } else { reject(400, "use a=open|close|center|stop|sweep|loop|halt, deg ou jog=-5..5"); return; }
  if (dancing) useServo = 0;  // comando manual assume o servo
  gentle = false;
  if (isSweep) startSweep(a == "loop" ? LOOP : ONCE);
  else { sweep = NONE; gateTarget = target; }
  Serial.printf("Servo: comando %s, de %ld para %d graus, %d%%\n", a.isEmpty() ? "posicao" : a.c_str(), lroundf(gateAngle), gateTarget, movePct());
  sendState();
}

void handleGateSpeed() {
  int v;
  if (!intArg("pct", v) || v < 1 || v > 100) { reject(400, "use pct=1..100"); return; }
  gatePct = v;
  Serial.printf("Servo: velocidade %d%%\n", gatePct);
  sendState();
}

void handleCalib() {
  String on = server.arg("on");
  if (on != "0" && on != "1") { reject(400, "use on=1 ou on=0"); return; }
  if (on == "1") {
    if (!servoArmed) { reject(409, "servo desativado: ative antes de calibrar"); return; }
    if (dancing) useServo = 0;
    stopSweep();
    calib = true;
  } else if (calib) {
    calib = false;
    gentle = true;
    gateTarget = constrain(gateTarget, gateMin, gateMax);
  }
  Serial.printf("Servo: calibracao %s\n", calib ? "iniciada" : "encerrada");
  sendState();
}

// Só grava o ângulo em que o servo está, já alcançado passo a passo na calibração.
void handleLimit() {
  String set = server.arg("set");
  if (!calib) { reject(409, "entre na calibracao antes"); return; }
  if (gateAngle != gateTarget) { reject(409, "aguarde o servo parar"); return; }
  int lo = gateMin, hi = gateMax;
  if (set == "min") lo = gateTarget;
  else if (set == "max") hi = gateTarget;
  else if (set == "reset") { lo = DEFAULT_MIN; hi = DEFAULT_MAX; }
  else { reject(400, "use set=min|max|reset"); return; }
  if (hi - lo < MIN_SPAN) { reject(400, "o minimo precisa ficar pelo menos 10 graus abaixo do maximo"); return; }
  if (!prefs.putInt("min", lo) || !prefs.putInt("max", hi)) { reject(500, "falha ao salvar os limites"); return; }
  gateMin = lo;
  gateMax = hi;
  Serial.printf("Servo: limites salvos, %d a %d graus\n", gateMin, gateMax);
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

  prefs.begin("servo");
  int lo = prefs.getInt("min", DEFAULT_MIN), hi = prefs.getInt("max", DEFAULT_MAX);
  if (lo >= 0 && hi <= 180 && hi - lo >= MIN_SPAN) { gateMin = lo; gateMax = hi; }
  gateAngle = gateTarget = gateCenter();
  Serial.printf("Servo: limites %d a %d graus\n", gateMin, gateMax);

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
  server.on("/api/gate/calib", HTTP_POST, handleCalib);
  server.on("/api/gate/limit", HTTP_POST, handleLimit);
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
    if (!wifiUp) { if (!(dancing && useServo)) stopSweep(); stopDance(); }  // sem rede o botão Parar não chega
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
  if (mode == BLINK && !(dancing && useLed) && now - lastToggle >= (unsigned long)blinkMs) {
    lastToggle = now;
    setLed(!ledOn);
  }
  // Movimento suave pelo tempo real decorrido: velocidade não depende do ritmo do loop.
  // 20 ms = um período do PWM; atualizar mais rápido que isso não chega ao servo.
  if (servoArmed && now - lastMove >= 20) {
    if (dancing && useServo && sweep == NONE) startSweep(LOOP);
    else if (sweep != NONE && gateAngle == gateTarget && now - legStart >= legDist * 1000 / SERVO_EST_DPS + 50) advanceSweep();
    int pct = movePct();
    float maxStep = pct >= 100 ? 180 : pct * DPS_PER_PCT * min(now - lastMove, MAX_DT_MS) / 1000.0f;
    lastMove = now;
    float diff = gateTarget - gateAngle;
    if (diff != 0) {
      gateAngle = fabsf(diff) <= maxStep ? gateTarget : gateAngle + (diff > 0 ? maxStep : -maxStep);
      writeServo(gateAngle);
      if (sweep == NONE && gateAngle == gateTarget) Serial.printf("Servo: angulo comandado chegou a %d graus\n", gateTarget);
    }
  }
}
