// Contrato entre a interface e qualquer portão (simulado hoje, ESP32 amanhã).
// A UI só conhece estes tipos; trocar o driver não exige mudar componentes.

export type GateState = 'closed' | 'opening' | 'open' | 'closing' | 'disconnected' | 'unknown'

export type LinkStatus = 'online' | 'connecting' | 'offline'

/** Leitura bruta dos sensores físicos. É a única fonte de verdade do estado. */
export interface GateSensors {
  /** Fim de curso "fechado" acionado. */
  closedLimit: boolean
  /** Fim de curso "aberto" acionado. */
  openLimit: boolean
  /** Sentido do motor, se em movimento. */
  motion: 'opening' | 'closing' | null
  /** Posição estimada 0 (fechado) … 1 (aberto); null se desconhecida. */
  position: number | null
  /** Fotocélula obstruída (reservado para a integração real). */
  photocellBlocked: boolean
}

export interface GateConnection {
  /** Link app ↔ central (rede local / servidor). */
  link: LinkStatus
  /** Módulo ESP32 respondendo. */
  device: LinkStatus
}

export interface GateCommand {
  id: string
  type: 'trigger'
  issuedAt: number
  /** Após este instante o dispositivo deve descartar o comando. */
  expiresAt: number
}

export type CommandAckStatus = 'accepted' | 'rejected' | 'expired' | 'timeout'

export interface CommandAck {
  commandId: string
  status: CommandAckStatus
  reason?: string
}

export interface GateSnapshot {
  sensors: GateSensors
  connection: GateConnection
}

/** Implementado pelo simulador e, futuramente, pelo driver ESP32. */
export interface GateDriver {
  readonly kind: 'simulated' | 'esp32'
  getSnapshot(): GateSnapshot
  /** Notifica a cada mudança de sensores ou conexão. Retorna unsubscribe. */
  subscribe(listener: (snapshot: GateSnapshot) => void): () => void
  /** Envia um pulso de acionamento e aguarda a confirmação do dispositivo. */
  sendCommand(command: GateCommand): Promise<CommandAck>
  dispose(): void
}

export const COMMAND_TTL_MS = 3000
