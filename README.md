# SmartHome — V1

Aplicativo próprio de automação residencial. A primeira versão controla o **portão deslizante da garagem** e ainda roda em **modo demonstração**: o portão é simulado e nada é enviado a equipamento físico.

PWA instalável no iPhone e no Android, tema escuro, mobile-first.

**App:** https://gustavodemelomartins-hub.github.io/smarthome/

## Instalar no celular

- **iPhone (Safari):** abra o endereço → botão Compartilhar → *Adicionar à Tela de Início*.
- **Android (Chrome):** abra o endereço → menu ⋮ → *Instalar app*.

Depois de instalado, abre em tela cheia e funciona offline.

## Uso

- Botão grande: *Abrir portão* / *Fechar portão*. O movimento leva ~8 s; comandos repetidos durante o movimento são bloqueados.
- Abaixo: status da conexão, do ESP32 e as últimas 5 atividades (salvas no aparelho).
- **Modo de desenvolvimento:** acrescente `#dev` à URL ou toque 5 vezes em "SmartHome" no topo. Permite derrubar a conexão, desligar o ESP32, simular posição desconhecida e limpar o histórico.

## Desenvolvimento

Requer Node 22+.

```bash
npm install
npm run dev        # servidor local
npm test           # testes (Vitest)
npm run build      # build de produção em dist/
npm run preview    # serve o build em http://localhost:4173/smarthome/
node scripts/make-icons.mjs   # regenera os ícones PNG
```

Deploy: todo push em `main` roda testes, build e publica no GitHub Pages (`.github/workflows/deploy.yml`).

## Arquitetura

```
src/
  devices/gate/
    types.ts                 contrato GateDriver: comando, confirmação (ack), sensores, conexão
    deriveState.ts           estado do portão a partir dos SENSORES (nunca do último comando)
    simulatedGateDriver.ts   simulador: central + fins de curso + perda de conexão
    useGate.ts               liga o driver à UI: bloqueio de duplicados, registro de atividades
    gate.test.ts
  core/activityLog.ts        histórico local (localStorage)
  components/                só apresentação; não conhece o simulador (exceto DevPanel)
  main.tsx                   ponto único onde o driver é escolhido
public/                      manifest, service worker, ícones
```

A UI conversa apenas com a interface `GateDriver`:

| Necessidade | Onde |
|---|---|
| Enviar acionamento | `sendCommand(command)` |
| Confirmação do comando | retorno `CommandAck` (`accepted` / `rejected` / `expired` / `timeout`) |
| Sensores de posição | `GateSensors` (fins de curso, motor, posição, fotocélula) via `subscribe` |
| Estado de conexão | `GateConnection` (link app↔central e ESP32) |
| Registro de atividades | `useActivityLog` |

Para integrar o hardware, cria-se um `Esp32GateDriver` que implementa `GateDriver` e troca-se a linha em `main.tsx`. Nenhum componente muda.

### Novos dispositivos

Cada tipo de dispositivo ganha sua pasta em `src/devices/<tipo>/` com o mesmo padrão (tipos, driver simulado, hook) e seu cartão em `components/`. Iluminação, irrigação, caixa-d'água etc. **não** estão implementados.

## Integração real — requisitos para a próxima fase

Ainda **não** existe comunicação externa, firmware, acionamento físico nem acesso pela internet. Ao implementar:

- **Estado pelos sensores:** fins de curso (aberto/fechado) no ESP32; o app nunca assume o estado pelo comando enviado.
- **Autenticação** do app e do dispositivo, e **comunicação criptografada** (TLS / chaves por dispositivo).
- **Comandos com expiração** (`expiresAt`, hoje 3 s) e ID único para impedir replay e execução atrasada.
- **Prevenção de acionamento involuntário:** confirmação/gesto deliberado, bloqueio durante movimento, rate limit.
- **Fotocélulas e proteções originais da central preservadas:** o ESP32 apenas simula o botão (contato seco/relé isolado) e nunca contorna fim de curso, fotocélula ou antiesmagamento.
- Acesso remoto pela internet somente após as camadas acima.

## Stack

React 19 · TypeScript · Vite · Tailwind CSS 4 · Lucide · SVG · Service worker próprio (sem plugin) · Vitest.
