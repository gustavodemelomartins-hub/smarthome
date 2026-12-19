import { LoaderCircle } from 'lucide-react'
import type { GateState } from '../devices/gate/types'
import { GateIllustration } from './GateIllustration'
import { BUTTON_LABEL, STATE_COLOR, STATE_LABEL } from './gatePresentation'

interface Props {
  state: GateState
  position: number | null
  canTrigger: boolean
  awaitingAck: boolean
  onTrigger: () => void
}

export function GateCard({ state, position, canTrigger, awaitingAck, onTrigger }: Props) {
  const moving = state === 'opening' || state === 'closing'
  // Barra de progresso no botão acompanha o percurso real informado pelos sensores.
  const progress = position === null ? 0 : state === 'closing' ? 1 - position : position

  return (
    <section className="rounded-[32px] bg-graphite-800 p-5 pt-6 shadow-[0_20px_60px_-30px_rgba(0,0,0,0.8)]">
      <div className="px-1">
        <h2 className="text-[17px] font-semibold tracking-tight">Portão da garagem</h2>
        <span
          key={state}
          className="fade-up mt-1 flex items-center gap-2 text-[15px] font-medium transition-colors duration-500"
          style={{ color: STATE_COLOR[state] }}
          aria-live="polite"
        >
          <span className="size-2 rounded-full" style={{ background: STATE_COLOR[state] }} />
          {STATE_LABEL[state]}
        </span>
      </div>

      <div className="mt-4 mb-6 px-1">
        <GateIllustration state={state} position={position} />
      </div>

      <button
        type="button"
        onClick={onTrigger}
        disabled={!canTrigger}
        className="relative h-16 w-full overflow-hidden rounded-[20px] bg-accent text-[17px] font-semibold text-white transition-[transform,background-color,opacity] duration-300 active:scale-[0.97] disabled:active:scale-100 disabled:bg-graphite-700 disabled:text-white/70"
      >
        {moving && (
          <span
            className="absolute inset-y-0 left-0 bg-accent/35"
            style={{ width: `${progress * 100}%` }}
            aria-hidden
          />
        )}
        <span key={BUTTON_LABEL[state]} className="fade-up relative flex items-center justify-center gap-2">
          {awaitingAck && <LoaderCircle className="size-5 animate-spin" aria-hidden />}
          {BUTTON_LABEL[state]}
        </span>
      </button>
    </section>
  )
}
