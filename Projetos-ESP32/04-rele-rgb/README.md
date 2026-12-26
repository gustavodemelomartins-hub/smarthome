# 04 — Iluminação RGB por relé

**Status: validado fisicamente em 26/12/2026**, com o transistor 2N2222A. Todos os passos do teste físico abaixo passaram.

O relé fica em paralelo com o botão da controladora RGB original (mousepad Exbom) e "aperta" esse botão por 200 ms.
Parte do firmware do experimento 03; o LED continua funcionando e o servo fica travado (`SERVO_ENABLED = false`).

## Ligação

| De | Para |
|----|------|
| GPIO 25 (D25) | resistor 1 kΩ → base (B) do 2N2222A |
| Base (B) | resistor 10 kΩ → GND |
| Emissor (E) | GND |
| Coletor (C) | IN do relé |
| 5 V da fonte externa | VCC do relé |
| GND da fonte externa | GND do relé e GND do ESP32 |
| COM | contato A do botão |
| NO | contato C do botão |
| NC | sem conexão |

A ordem dos pinos do 2N2222A varia com o fabricante (E-B-C ou C-B-E): confira no datasheet ou com o multímetro.

GPIO 25 em HIGH: transistor conduz, IN vai ao GND, relé aciona. Em LOW: IN fica solto, relé desliga.
O resistor de 10 kΩ mantém o transistor desligado enquanto o ESP32 inicia ou está sem energia.

Somente baixa tensão. Nada de 127/220 V neste relé.

GPIO 25: livre no projeto (23 = LED, 18 = servo), aceita saída e não é pino de boot. O firmware confere isso na compilação.

## Por que o transistor

O módulo é de 5 V e aciona com IN em LOW. Os 3,3 V do ESP32 em HIGH não desligavam essa entrada.

### Resultado do 1º teste físico

- O relé aciona o botão original corretamente.
- IN solto: o relé libera. IN no ESP32: fica acionado o tempo todo, e o aperto longo apaga a iluminação.
- Ao tocar em "Alterar efeito", o LED verde do módulo só pisca levemente.

No firmware, o GPIO 25 foi lido no próprio pino: HIGH em repouso, LOW por 3000 ms no acionamento e HIGH depois. Não há conflito com outro pino.
O multímetro confirmou o funcionamento correto do GPIO 25 (valores não registrados). Conclusão: incompatibilidade elétrica, não firmware.

## Configuração

No topo de `smarthome/smarthome.ino`: `RELAY_PIN`, `RELAY_ON_LEVEL`, `RELAY_PULSE_MS` (200) e `RELAY_LOCK_MS` (500, intervalo mínimo entre apertos).

Wi-Fi: `smarthome/secrets.h`, fora do git (mesmo do experimento 03).

## Gravar

Pelo cabo, a partir de `Projetos-ESP32` (confira a porta com `arduino-cli board list`):

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 -u -p COM3 .\04-rele-rgb\smarthome
arduino-cli monitor -p COM3 -c baudrate=115200
```

## Teste físico

Primeiro **sem** COM e NO ligados ao mousepad, montando com tudo desligado:

1. Ligue o ESP32 e depois a fonte do relé. O relé deve ficar desligado.
2. Meça D25 em relação ao GND: cerca de 0 V.
3. Abra `http://esp32-led.local` e toque em **Alterar efeito**: o relé liga e solta em seguida, e o contador sobe 1.
4. Aperte EN (reset) no ESP32: o relé não pode clicar.
5. Desligue o roteador por alguns segundos e religue: o relé não pode clicar.

Depois ligue COM em A e NO em C, com o mousepad desligado:

6. Ligue o mousepad e toque em **Alterar efeito**: um toque, uma mudança de efeito, e a iluminação continua acesa.

Se o relé ficar sempre ligado ou nunca ligar, desligue a fonte do relé e confira os pinos do transistor.

## Monitor serial

```
Rele: GPIO 25 desligado (nivel LOW)
[7485 ms] Rele: acionado (#1) | GPIO 25 = HIGH
[7685 ms] Rele: desligado apos 200 ms | GPIO 25 = LOW
ERRO 429 em /api/rgb/press: aguarde: acionamento anterior muito recente
```

## API

| Método | Caminho | Efeito |
|--------|---------|--------|
| POST | `/api/rgb/press` | Um pulso no relé. `429` se vier a menos de 500 ms do anterior |
| GET | `/api/state` | Ganhou `rgb: {count, lock}` |

O contador zera quando o ESP32 reinicia. Ele confirma que o firmware executou o pulso, não que o contato do relé fechou nem que o efeito mudou.

## Próxima etapa (não iniciada)

Investigar a troca da controladora original pelo ESP32, com controle de cor, intensidade e efeitos.
