import type { CommandAck, GateCommand, GateDriver, GateSnapshot, LinkStatus } from './types'

export const TRAVEL_MS = 8000
const TICK_MS = 16
const ACK_LATENCY_MS = 250
const RECONNECT_MS = 900

// Partida e parada suaves, como um motor com rampa.
const ease = (t: number) => t * t * (3 - 2 * t)

/**
 * Simula a central do portão + sensores de fim de curso.
 * O "mundo físico" (posição/motor) continua rodando mesmo com a conexão caída;
 * o app só volta a enxergá-lo quando o link é restabelecido.
 */
export class SimulatedGateDriver implements GateDriver {
  readonly kind = 'simulated' as const

  private position = 0
  private positionKnown = true
  private motion: 'opening' | 'closing' | null = null
  private travel: { from: number; to: number; start: number; duration: number } | null = null
  private timer: ReturnType<typeof setInterval> | null = null
  private link: LinkStatus = 'online'
  private device: LinkStatus = 'online'
  private listeners = new Set<(s: GateSnapshot) => void>()
  private snapshot: GateSnapshot
  private pending = new Set<ReturnType<typeof setTimeout>>()

  constructor(initialPosition: 0 | 1 = 0) {
    this.position = initialPosition
    this.snapshot = this.build()
  }

  getSnapshot = () => this.snapshot

  subscribe = (listener: (s: GateSnapshot) => void) => {
    this.listeners.add(listener)
    return () => this.listeners.delete(listener)
  }

  sendCommand(command: GateCommand): Promise<CommandAck> {
    return new Promise((resolve) => {
      const reachable = this.link === 'online' && this.device === 'online'
      this.later(reachable ? ACK_LATENCY_MS : 1500, () => {
        if (!reachable) return resolve({ commandId: command.id, status: 'timeout', reason: 'Dispositivo sem resposta' })
        if (Date.now() > command.expiresAt) return resolve({ commandId: command.id, status: 'expired' })
        if (this.motion) return resolve({ commandId: command.id, status: 'rejected', reason: 'Portão em movimento' })
        // Pulso da central: aberto → fecha; fechado → abre; parado no meio → fecha (mais seguro).
        this.startTravel(this.positionKnown && this.position <= 0 ? 1 : 0)
        resolve({ commandId: command.id, status: 'accepted' })
      })
    })
  }

  // ---- Controles do modo de desenvolvimento ----

  setLinkOnline(online: boolean) {
    this.setConnection('link', online)
  }

  setDeviceOnline(online: boolean) {
    this.setConnection('device', online)
  }

  /** Simula perda de referência: portão parado entre os fins de curso. */
  setUnknownPosition() {
    this.stopTravel()
    this.position = 0.4
    this.positionKnown = false
    this.emit()
  }

  dispose() {
    this.stopTravel()
    this.pending.forEach(clearTimeout)
    this.pending.clear()
    this.listeners.clear()
  }

  // ---- Internos ----

  private setConnection(key: 'link' | 'device', online: boolean) {
    if (!online) {
      this[key] = 'offline'
      return this.emit()
    }
    if (this[key] !== 'offline') return
    this[key] = 'connecting'
    this.emit()
    this.later(RECONNECT_MS, () => {
      this[key] = 'online'
      this.emit()
    })
  }

  private startTravel(to: number) {
    const from = this.position
    this.motion = to > from ? 'opening' : 'closing'
    this.positionKnown = true
    this.travel = { from, to, start: Date.now(), duration: TRAVEL_MS * Math.abs(to - from) }
    this.timer = setInterval(() => this.tick(), TICK_MS)
    this.emit()
  }

  private tick() {
    if (!this.travel) return
    const { from, to, start, duration } = this.travel
    const t = Math.min(1, (Date.now() - start) / duration)
    this.position = from + (to - from) * ease(t)
    if (t >= 1) this.stopTravel()
    this.emit()
  }

  private stopTravel() {
    if (this.timer) clearInterval(this.timer)
    this.timer = null
    this.travel = null
    this.motion = null
  }

  private later(ms: number, fn: () => void) {
    const id = setTimeout(() => {
      this.pending.delete(id)
      fn()
    }, ms)
    this.pending.add(id)
  }

  private build(): GateSnapshot {
    return {
      sensors: {
        closedLimit: this.positionKnown && !this.motion && this.position <= 0,
        openLimit: this.positionKnown && !this.motion && this.position >= 1,
        motion: this.motion,
        position: this.positionKnown ? this.position : null,
        photocellBlocked: false,
      },
      connection: { link: this.link, device: this.device },
    }
  }

  private emit() {
    const next = this.build()
    // Sem link o app não recebe leituras novas: mantém a última conhecida até reconectar.
    if (this.link !== 'online' || this.device !== 'online') {
      if (next.connection.link === this.snapshot.connection.link && next.connection.device === this.snapshot.connection.device) return
      next.sensors = this.snapshot.sensors
    }
    this.snapshot = next
    this.listeners.forEach((l) => l(this.snapshot))
  }
}
