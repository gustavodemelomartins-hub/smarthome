import { useEffect, useRef, useState } from 'react'
import { useActivityLog } from './core/activityLog'
import { DevPanel } from './components/DevPanel'
import { GateCard } from './components/GateCard'
import { Header } from './components/Header'
import { StatusDetails } from './components/StatusDetails'
import type { SimulatedGateDriver } from './devices/gate/simulatedGateDriver'
import type { LinkStatus } from './devices/gate/types'
import { useGate } from './devices/gate/useGate'

const isDevHash = () => location.hash === '#dev'

export function App({ driver }: { driver: SimulatedGateDriver }) {
  const { entries, log, clear } = useActivityLog()
  const { state, snapshot, canTrigger, awaitingAck, trigger } = useGate(driver, log)
  const [dev, devControls] = useDevMode()
  const { link, device } = snapshot.connection
  const overall: LinkStatus = link === 'online' && device === 'online' ? 'online' : link === 'offline' || device === 'offline' ? 'offline' : 'connecting'

  return (
    <main className="mx-auto flex min-h-dvh max-w-md flex-col gap-7 px-5 pt-[max(1.5rem,env(safe-area-inset-top))] pb-[max(2rem,env(safe-area-inset-bottom))]">
      <Header connection={overall} onSecretTap={devControls.tap} />

      <GateCard
        state={state}
        position={snapshot.sensors.position}
        canTrigger={canTrigger}
        awaitingAck={awaitingAck}
        onTrigger={() => {
          navigator.vibrate?.(12)
          void trigger()
        }}
      />

      <StatusDetails connection={snapshot.connection} activities={entries} />

      <p className="mt-auto px-2 text-center text-[12px] leading-relaxed text-white/35">
        Modo demonstração · simulação local, ainda não conectada ao equipamento físico.
      </p>

      {dev && <div className="h-56 shrink-0" aria-hidden />}
      {dev && <DevPanel driver={driver} connection={snapshot.connection} onClearHistory={clear} onClose={devControls.close} />}
    </main>
  )
}

function useDevMode() {
  const [dev, setDev] = useState(isDevHash)
  const taps = useRef<number[]>([])

  useEffect(() => {
    const onHash = () => setDev(isDevHash())
    addEventListener('hashchange', onHash)
    return () => removeEventListener('hashchange', onHash)
  }, [])

  const open = () => {
    history.replaceState(null, '', '#dev')
    setDev(true)
  }
  const close = () => {
    history.replaceState(null, '', location.pathname + location.search)
    setDev(false)
  }
  const tap = () => {
    const now = Date.now()
    taps.current = [...taps.current.filter((t) => now - t < 2000), now]
    if (taps.current.length >= 5) {
      taps.current = []
      open()
    }
  }
  return [dev, { tap, close }] as const
}
