// Experimento 01: LED externo no GPIO 23 pisca 1 s aceso / 1 s apagado.
const int LED_PIN = 23;

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  Serial.println("Blink GPIO 23 iniciado");
}

void loop() {
  digitalWrite(LED_PIN, HIGH);
  Serial.println("LED ligado");
  delay(1000);
  digitalWrite(LED_PIN, LOW);
  Serial.println("LED desligado");
  delay(1000);
}
