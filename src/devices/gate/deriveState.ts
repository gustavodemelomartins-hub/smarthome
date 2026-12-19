import type { GateSnapshot, GateState } from './types'

/** Estado vem dos sensores e da conexão — nunca do último comando enviado. */
export function deriveGateState({ sensors, connection }: GateSnapshot): GateState {
  if (connection.link !== 'online' || connection.device !== 'online') return 'disconnected'
  if (sensors.motion) return sensors.motion
  // Ambos fins de curso acionados = leitura inconsistente.
  if (sensors.closedLimit && sensors.openLimit) return 'unknown'
  if (sensors.closedLimit) return 'closed'
  if (sensors.openLimit) return 'open'
  return 'unknown'
}

export function isMoving(state: GateState) {
  return state === 'opening' || state === 'closing'
}
