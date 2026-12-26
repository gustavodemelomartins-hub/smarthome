# Projetos-ESP32

Base de experimentos com ESP32 rumo à automação residencial (portão, iluminação, ventiladores).
Cada experimento é validado sozinho antes do próximo.

## Hardware

| Item | Detalhe |
|------|---------|
| Placa | ESP32 DevKit 30 pinos, chip ESP32-D0WD rev v1.0, 4 MB flash |
| USB-serial | WCH CH9102 (VID 1A86, PID 55D4), driver nativo do Windows |
| Porta | COM3 (pode mudar se trocar a porta USB) |

Cabo micro-USB precisa ser **de dados**. Cabo só de carga acende a placa, mas o Windows não a detecta.

## Ferramentas

- Arduino CLI 1.6.1 (`C:\Program Files\Arduino CLI`), instalado via `winget install ArduinoSA.CLI`
- Core `esp32:esp32` 4.0.0 (índice `https://espressif.github.io/arduino-esp32/package_esp32_index.json`)
- Placa (FQBN): `esp32:esp32:esp32` (ESP32 Dev Module)
- Upload automático: não precisa apertar BOOT.

## Comandos

```powershell
arduino-cli board list
arduino-cli compile --fqbn esp32:esp32:esp32 -u -p COM3 .\02-led-web\led_web
arduino-cli monitor -p COM3 -c baudrate=115200
```

## Experimentos

| # | Pasta | O que faz | Status |
|---|-------|-----------|--------|
| 01 | [01-blink-gpio23](01-blink-gpio23/) | LED no GPIO 23 pisca 1 s / 1 s | Validado |
| 02 | [02-led-web](02-led-web/) | LED controlado pelo navegador do iPhone via Wi-Fi | Validado no iPhone |
| 04 | [04-rele-rgb](04-rele-rgb/) | Relé no GPIO 25 aperta o botão da controladora RGB do mousepad | Validado (com 2N2222A) |
| 05 | [05-servomotor](05-servomotor/) | Servo liberado e Modo Dança (servo + LED + relé RGB) | Validado na bancada, 45° a 135° |

## Credenciais

Senhas ficam em `secrets.h` (ignorado pelo git). Para um experimento novo, copie `secrets.example.h` para `secrets.h`.
Nunca coloque senha direto no `.ino`.

## Segurança

- Relé: só em baixa tensão (experimento 04). Carga de 127/220 V: **ainda não**.
- GPIO do ESP32 trabalha em 3,3 V e fornece pouca corrente: LED sempre com resistor.
