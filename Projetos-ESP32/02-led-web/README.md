# 02 — LED pelo navegador (Wi-Fi)

Servidor web no ESP32. Página responsiva para iPhone com estado do LED, botões Ligar / Desligar / Piscar,
controle de velocidade (100–2000 ms) e indicador de conexão.

## Ligação

Mesma do experimento 01 (D23 → resistor → LED → GND).

## Configurar

1. Copie `led_web/secrets.example.h` para `led_web/secrets.h`.
2. Preencha `WIFI_SSID` (rede **2,4 GHz**), `WIFI_PASS` e `OTA_PASS` (senha que você inventa para gravar pelo Wi-Fi).
3. `secrets.h` é ignorado pelo git.

## Gravar

Pelo cabo:
```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 -u -p COM3 .\led_web
```

Pelo Wi-Fi (OTA), depois da primeira gravação pelo cabo. Troque `<IP>` pelo IP da placa; a senha é o `OTA_PASS`:
```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 -u -p <IP> --upload-field password=<OTA_PASS> .\led_web
```

## Usar

iPhone na mesma rede Wi-Fi: abra `http://esp32-led.local` ou `http://<IP>`.
Dica: no Safari, Compartilhar → "Adicionar à Tela de Início" para virar ícone de app.

Enquanto conecta ao Wi-Fi o LED pisca rápido. Se piscar rápido sem parar, o nome da rede ou a senha estão errados.

## API

| Método | Caminho | Efeito |
|--------|---------|--------|
| GET | `/api/state` | JSON: `mode`, `led`, `ms`, `rssi`, `uptime`, `ip` |
| POST | `/api/mode?m=on\|off\|blink` | Muda modo |
| POST | `/api/speed?ms=100..2000` | Tempo aceso = tempo apagado (valor limitado à faixa) |

Esta API é a base para os próximos dispositivos (relé, servo): mesmo padrão de `/api/...`.
