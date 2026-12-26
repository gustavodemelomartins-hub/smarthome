# 05 — Servomotor e Modo Dança

**Status: validado fisicamente na bancada**, com o servo sem carga, incluindo calibração, velocidade até 100%, testes de desempenho e dança no máximo. Limites salvos na placa ao fim do teste: 7° a 176°.

A primeira versão (servo de 45° a 135° e Modo Dança) foi validada na bancada, com o servo sem carga.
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

Tudo fica no cartão "Portão experimental". O servo começa desativado após qualquer reinício e só se move depois de **Ativar servo** ou **Iniciar Dança**.

Sem sensor, o ESP32 não sabe onde o eixo está: o aplicativo mostra o ângulo **comandado**, e **o primeiro movimento ao ativar pode ser rápido**.

### Limites e calibração

- Faixa inicial: 45° a 135°. Ângulo manual, Abrir, Fechar, testes e dança nunca passam dos limites salvos.
- **Calibrar limites** libera passos de 1° ou 5°, sempre devagar, de 0° a 180°.
- **Salvar mínimo** e **Salvar máximo** gravam o ângulo atual, com confirmação e só com o comando parado. Entre os dois ficam pelo menos 10°.
- Os limites ficam na memória da placa e sobrevivem a reinício e a nova gravação. **Voltar a 45–135** desfaz.
- Ao concluir fora dos limites, o servo volta devagar para dentro deles.

Se o servo zumbir, travar ou esquentar, passou do curso mecânico: volte alguns graus antes de salvar. Muitos SG90 não alcançam 0° ou 180° reais.

### Velocidade

De 1 a 99%, a rampa é de 6°/s por ponto (5% = 30°/s, o valor inicial). Em 100%, o destino vai direto ao servo, sem rampa, e a velocidade real depende dele, da carga e da fonte. O PWM continua em 50 Hz, com pulsos de 500 a 2400 µs.

### Testes de desempenho

| Botão | Efeito |
|---|---|
| Centralizar | Vai ao meio dos limites |
| Curso máximo calibrado | Mínimo, máximo e centro, uma vez |
| Movimento contínuo | Vai e volta entre os limites até parar |
| Velocidade máxima | Põe a velocidade em 100%; não move o servo sozinho |
| Parar imediatamente | Corta o sinal do servo, encerra a dança e desativa o servo |

**Parar** só congela o ângulo comandado. Em 100% isso não interrompe o movimento, porque o servo já recebeu o destino. **Parar imediatamente** corta o sinal: o servo fica sem força para segurar carga e precisa ser ativado de novo.

Um ciclo é uma ida e volta comandada. Em velocidades altas, o firmware espera um tempo estimado de chegada (400°/s, `SERVO_EST_DPS`). Se o servo inverter antes de chegar ao fim, diminua esse valor.

## Modo Dança

LED e relé seguem um relógio único: um ciclo dura 4,2 s a 100% de velocidade geral. O servo tem ritmo próprio, para chegar à velocidade máxima sem acelerar o relé nem o LED.

| Controle | Faixa | Inicial |
|---|---|---|
| Velocidade geral | 1 a 100%, multiplica as demais | 50% |
| Velocidade do servo | 1 a 100% | 10% |
| Amplitude do servo | 5° até o curso todo calibrado | 20° para cada lado |
| Piscadas do LED | 1 a 10 por ciclo | 4 |
| Troca de efeito RGB | um pulso a cada 1 a 8 meios ciclos | 2 |
| Participam | servo, LED, relé | todos |

A velocidade do servo na dança é a dele vezes a geral. Para o máximo, deixe as duas em 100% e ajuste LED e relé nos controles deles.

- Tudo pode mudar durante a dança. Os valores voltam ao inicial quando o ESP32 reinicia.
- O relé nunca fica acionado: cada troca é um pulso de 200 ms, com no mínimo 2 s entre pulsos. A placa Exbom decide a cor ou o efeito.
- **Parar** solta o relé, apaga o LED e leva o servo devagar ao centro.
- Comando manual de servo ou LED durante a dança tira esse componente dela.
- A dança para sozinha se o Wi-Fi cair, e nunca inicia sozinha.

## Gravar

A partir de `Projetos-ESP32`, com `smarthome/secrets.h` da rede Fundo (fora do git):

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 -u -p COM3 .\05-servomotor\smarthome
arduino-cli monitor -p COM3 -c baudrate=115200
```

## Teste físico da versão ampliada

Servo sem carga, eixo livre, fonte externa de 5 V. Deixe a mão perto da fonte.

1. **Ativar servo**, depois **Curso máximo calibrado** a 5%.
2. Repita a 20%, 50% e 100%. Se o ESP32 reiniciar, a fonte não aguenta: volte à velocidade anterior.
3. **Movimento contínuo** e, no meio do caminho, **Parar imediatamente**: o servo para na hora.
4. **Calibrar limites**: avance em passos de 5° e depois de 1°, e salve cada lado antes de zumbir.
5. Repita o curso a 5% e só depois a 100% com os novos limites.
6. Modo Dança a baixa velocidade, depois com amplitude total e as duas velocidades em 100%.

## API nova

| Método | Caminho | Efeito |
|---|---|---|
| POST | `/api/gate?a=` | Além de `open`, `close` e `stop`: `center`, `sweep`, `loop`, `halt` |
| POST | `/api/gate?jog=-5..5` | Passo de calibração |
| POST | `/api/gate/calib?on=1` ou `on=0` | Entra ou sai da calibração |
| POST | `/api/gate/limit?set=min`, `max` ou `reset` | Salva o ângulo atual como limite, ou volta a 45–135 |
| POST | `/api/gate/speed?pct=1..100` | Velocidade; substitui o antigo `dps` |
| POST | `/api/dance?on=1` ou `on=0` | Inicia ou para |
| POST | `/api/dance?<parâmetro>=<valor>` | `speed`, `servo`, `amp`, `led`, `relay`, `useServo`, `useLed`, `useRelay` (0 ou 1) |
| GET | `/api/state` | Ganhou `dance` e, em `gate`, `pct`, `calib`, `sweep` e `cycles` |

As demais rotas dos experimentos 03 e 04 não mudaram. Valor fora da faixa recebe `400` e nada é aplicado.
