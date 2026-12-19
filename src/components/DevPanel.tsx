import { Wrench, X } from 'lucide-react'
import type { SimulatedGateDriver } from '../devices/gate/simulatedGateDriver'
import type { GateConnection } from '../devices/gate/types'

interface Props {
  driver: SimulatedGateDriver
  connection: GateConnection
  onClearHistory: () => void
  onClose: () => void
}

/** Controles de teste do simulador. Só aparece com #dev na URL ou 5 toques em "SmartHome". */
export function DevPanel({ driver, connection, onClearHistory, onClose }: Props) {
  return (
    <div className="fade-up fixed inset-x-0 bottom-0 z-10 mx-auto max-w-md rounded-t-[28px] bg-graphite-700 p-5 pb-[max(1.25rem,env(safe-area-inset-bottom))] shadow-[0_-20px_60px_rgba(0,0,0,0.6)]">
      <div className="mb-4 flex items-center justify-between">
        <p className="flex items-center gap-2 text-[15px] font-semibold">
          <Wrench className="size-4 text-mist" aria-hidden /> Modo de desenvolvimento
        </p>
        <button type="button" onClick={onClose} aria-label="Fechar modo de desenvolvimento" className="rounded-full p-1.5 text-mist active:bg-white/10">
          <X className="size-5" />
        </button>
      </div>
      <div className="space-y-2">
        <Toggle label="Conexão com a central" on={connection.link !== 'offline'} onChange={(v) => driver.setLinkOnline(v)} />
        <Toggle label="ESP32 ligado" on={connection.device !== 'offline'} onChange={(v) => driver.setDeviceOnline(v)} />
        <div className="grid grid-cols-2 gap-2 pt-2">
          <DevButton onClick={() => driver.setUnknownPosition()}>Posição desconhecida</DevButton>
          <DevButton onClick={onClearHistory}>Limpar histórico</DevButton>
        </div>
      </div>
    </div>
  )
}

function Toggle({ label, on, onChange }: { label: string; on: boolean; onChange: (v: boolean) => void }) {
  return (
    <label className="flex items-center justify-between rounded-2xl bg-graphite-800 px-4 py-3 text-[15px]">
      {label}
      <input type="checkbox" role="switch" checked={on} onChange={(e) => onChange(e.target.checked)} className="peer sr-only" />
      <span className="relative h-7 w-12 rounded-full bg-graphite-600 transition-colors peer-checked:bg-ok after:absolute after:top-0.5 after:left-0.5 after:size-6 after:rounded-full after:bg-white after:transition-transform peer-checked:after:translate-x-5 peer-focus-visible:ring-2 peer-focus-visible:ring-accent" />
    </label>
  )
}

function DevButton({ children, onClick }: { children: string; onClick: () => void }) {
  return (
    <button type="button" onClick={onClick} className="rounded-2xl bg-graphite-800 px-3 py-3 text-[14px] font-medium text-white/85 active:bg-graphite-600">
      {children}
    </button>
  )
}
