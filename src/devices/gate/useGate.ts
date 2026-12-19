import { useCallback, useEffect, useRef, useState, useSyncExternalStore } from 'react'
import type { ActivityTone } from '../../core/activityLog'
import { deriveGateState, isMoving } from './deriveState'
import { COMMAND_TTL_MS, type GateDriver, type GateState } from './types'

type Log = (text: string, tone?: ActivityTone) => void

/** Liga um GateDriver à UI: estado derivado, bloqueio de comandos e registro de atividades. */
export function useGate(driver: GateDriver, log: Log) {
  const snapshot = useSyncExternalStore(driver.subscribe, driver.getSnapshot)
  const state = deriveGateState(snapshot)
  const [awaitingAck, setAwaitingAck] = useState(false)
  const prev = useRef<GateState>(state)
  const lastPhysical = useRef<GateState>(state)

  // Registra transições observadas pelos sensores.
  useEffect(() => {
    const was = prev.current
    prev.current = state
    if (was === state) return
    if (state === 'disconnected') return log('Conexão perdida', 'warning')
    if (was === 'disconnected') log('Conexão restabelecida', 'info')
    const changed = state !== lastPhysical.current
    lastPhysical.current = state
    if (!changed) return
    if (state === 'open') log('Portão aberto', 'warning')
    if (state === 'closed') log('Portão fechado', 'success')
    if (state === 'unknown') log('Posição desconhecida', 'warning')
  }, [state, log])

  const canTrigger = !awaitingAck && !isMoving(state) && state !== 'disconnected'

  const trigger = useCallback(async () => {
    if (!canTrigger) return
    setAwaitingAck(true)
    const now = Date.now()
    try {
      const ack = await driver.sendCommand({ id: crypto.randomUUID(), type: 'trigger', issuedAt: now, expiresAt: now + COMMAND_TTL_MS })
      // Sentido real vem do motor reportado, não do botão (ex.: posição desconhecida fecha).
      const motion = driver.getSnapshot().sensors.motion
      if (ack.status === 'accepted') log(motion === 'closing' ? 'Fechamento solicitado' : motion === 'opening' ? 'Abertura solicitada' : 'Acionamento enviado', 'info')
      else log(`Comando não executado${ack.reason ? `: ${ack.reason}` : ''}`, 'warning')
    } finally {
      setAwaitingAck(false)
    }
  }, [canTrigger, driver, log, state])

  return { state, snapshot, awaitingAck, canTrigger, trigger }
}
