# 01 — Blink no GPIO 23

LED externo pisca: 1 s aceso, 1 s apagado. Monitor serial (115200) mostra "LED ligado" / "LED desligado".

## Ligação

```
ESP32 D23 ──[ resistor ]──► LED perna longa (+, ânodo)
                            LED perna curta (−, cátodo) ──► ESP32 GND
```

- D23 fica na mesma fileira do 3V3, na ponta oposta ao conector USB.
- Resistor entre 220 Ω e 1 kΩ. Valores maiores deixam o LED mais fraco.
- Antes deste experimento o fio estava no 3V3 (LED sempre aceso). Mudou para D23 para o código controlar.

## Gravar

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 -u -p COM3 .\blink_gpio23
```

## Resultado

Gravado em 23/12/2026 pela COM3 sem botão BOOT. LED piscando confirmado visualmente e pelo serial.
