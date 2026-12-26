# 05 — Servomotor e Modo Dança

**Status: validado fisicamente na bancada**, com o servo sem carga e na faixa de 45° a 135°. Fora dessa faixa, nada foi testado.

Na validação, o servo foi a 80°, 100°, 45°, 135° e 90°, e a dança rodou cerca de 30 s (velocidade 50% e 80%, amplitude 20° e 30°), com 5 pulsos do relé e nenhum reinício. Movimento, LED, trocas de efeito e retorno ao centro foram confirmados visualmente.

Parte do firmware 04 validado, que continua intacto em `04-rele-rgb`. O circuito é o mesmo: nenhum componente, GPIO ou fio novo.

- Servo liberado (`SERVO_ENABLED = true`) no cartão e nas rotas `/api/gate` que já existiam.
- Modo Dança: servo, LED e relé RGB na mesma rotina, executada no ESP32.

## Ligação

| Componente | GPIO | Sinal |
|---|---|---|
| Servo SG90 | 18 | PWM de 50 Hz (LEDC), o único PWM do projeto |
| LED comum | 23 | liga/desliga |
| Relé RGB, via 2N2222A | 25 | pulso de 200 ms ([ligação](../04-rele-rgb/README.md)) |

Não há conflito de PWM: LED e relé são saídas digitais.

**Alimentação do servo:** 5 V da fonte externa, nunca do 3V3. GND da fonte, do servo e do ESP32 em comum. Um SG90 travado pode puxar cerca de 700 mA, então use fonte de 5 V com pelo menos 1 A.

**Só na bancada:** sem o motor do portão e com o servo sem carga.

## Servo

- Faixa liberada: 45° a 135°, centro em 90°. Para ampliar, mude `GATE_MIN` e `GATE_MAX` no `.ino` e os textos e limites do controle de ângulo em `page.h`, só após validação física.
- Começa desativado após qualquer reinício e só se move depois de **Ativar servo** ou **Iniciar Dança**.
- Ao ativar, vai para 90°. Sem sensor, o ESP32 não sabe onde o eixo está, então **esse primeiro movimento pode ser rápido**. Os seguintes são graduais.

## Modo Dança

Os três componentes seguem um relógio único. Um ciclo é uma ida e volta completa do servo e dura 4,2 s a 100% de velocidade geral.

| Controle | Faixa | Inicial |
|---|---|---|
| Velocidade geral | 1 a 100% | 50% |
| Velocidade do servo | 25, 50, 75 ou 100% do ciclo | 100% |
| Amplitude do servo | 5° a 45° para cada lado | 20° |
| Piscadas do LED | 1 a 10 por ciclo | 4 |
| Troca de efeito RGB | um pulso a cada 1 a 8 meios ciclos | 2 |
| Participam | servo, LED, relé | todos |

- Tudo pode mudar durante a dança. Os valores voltam ao inicial quando o ESP32 reinicia.
- O relé nunca fica acionado: cada troca é um pulso de 200 ms, com no mínimo 2 s entre pulsos. A placa Exbom decide a cor ou o efeito.
- **Parar** solta o relé, apaga o LED e leva o servo ao centro na velocidade do cartão do portão.
- Comando manual de servo ou LED durante a dança tira esse componente dela.
- A dança para sozinha se o Wi-Fi cair, e nunca inicia sozinha.

## Gravar

A partir de `Projetos-ESP32`, com `smarthome/secrets.h` da rede Fundo (fora do git):

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 -u -p COM3 .\05-servomotor\smarthome
arduino-cli monitor -p COM3 -c baudrate=115200
```

## Teste físico

1. Servo sem carga, eixo livre, alimentado pela fonte externa de 5 V.
2. No cartão do portão, toque em **Ativar servo**: vai para 90° e para, sem tremer.
3. Arraste o ângulo para 80° e 100°, depois use **Fechar** (45°) e **Abrir** (135°): movimento gradual, sem forçar no fim.
4. Em Modo Dança, toque em **Iniciar Dança**: servo oscila, LED pisca e o RGB troca de efeito.
5. Mude cada controle durante a dança.
6. Toque em **Parar**: LED apaga, relé solta, servo volta ao centro.
7. Aperte EN: nada se move nem inicia sozinho.

Se o servo zumbir, travar ou o ESP32 reiniciar, toque em **Parar**, depois em **Desativar servo**, e desligue a fonte. O monitor mostra `queda de tensao` se a causa for a alimentação.

## API nova

| Método | Caminho | Efeito |
|---|---|---|
| POST | `/api/dance?on=1` ou `on=0` | Inicia ou para |
| POST | `/api/dance?<parâmetro>=<valor>` | `speed`, `servo`, `amp`, `led`, `relay`, `useServo`, `useLed`, `useRelay` (0 ou 1) |
| GET | `/api/state` | Ganhou `dance` |

As rotas dos experimentos 03 e 04 não mudaram. Valor fora da faixa recebe `400` e nada é aplicado.
