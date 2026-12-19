import type { GateState } from '../devices/gate/types'
import { STATE_COLOR } from './gatePresentation'

const TRAVEL = 222 // px que a folha percorre até sumir atrás do muro

interface Props {
  state: GateState
  /** 0 fechado … 1 aberto; null = desconhecida. */
  position: number | null
}

/** Portão deslizante em SVG. A posição vem dos sensores (via driver), não de animação própria. */
export function GateIllustration({ state, position }: Props) {
  const known = position !== null
  const x = (known ? position : 0.4) * TRAVEL
  const color = STATE_COLOR[state]
  const moving = state === 'opening' || state === 'closing'
  const slats = Array.from({ length: 15 }, (_, i) => 40 + i * 14)

  return (
    <svg viewBox="0 0 320 172" className="w-full h-auto" role="img" aria-label="Portão da garagem">
      <defs>
        <linearGradient id="slat" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0" stopColor="#f2f2f7" />
          <stop offset="1" stopColor="#9a9aa0" />
        </linearGradient>
        <linearGradient id="drive" x1="0" y1="0" x2="0" y2="1">
          <stop offset="0" stopColor={color} stopOpacity="0" />
          <stop offset="1" stopColor={color} stopOpacity="0.22" />
        </linearGradient>
        <linearGradient id="wall" x1="0" y1="0" x2="1" y2="0">
          <stop offset="0" stopColor="#2e2e33" />
          <stop offset="1" stopColor="#242428" />
        </linearGradient>
      </defs>

      {/* Brilho do vão: aparece conforme o portão abre */}
      <rect x="32" y="56" width="216" height="96" fill="url(#drive)" opacity={x / TRAVEL} />

      {/* Trilho */}
      <rect x="14" y="152" width="306" height="3" rx="1.5" fill="#3a3a3f" />

      {/* Folha do portão */}
      <g transform={`translate(${x} 0)`} opacity={known ? 1 : 0.55}>
        <rect x="32" y="58" width="218" height="6" rx="2" fill="url(#slat)" />
        <rect x="32" y="140" width="218" height="6" rx="2" fill="url(#slat)" />
        {slats.map((sx) => (
          <rect key={sx} x={sx} y="62" width="5" height="80" rx="2.5" fill="url(#slat)" />
        ))}
        <circle cx="62" cy="150" r="3.5" fill="#5a5a60" />
        <circle cx="220" cy="150" r="3.5" fill="#5a5a60" />
      </g>

      {/* Muro onde a folha se recolhe (desenhado por cima) */}
      <rect x="258" y="50" width="62" height="102" fill="url(#wall)" />
      <rect x="250" y="36" width="16" height="116" rx="3" fill="#3a3a3f" />

      {/* Pilar esquerdo + sinaleira */}
      <rect x="16" y="36" width="16" height="116" rx="3" fill="#3a3a3f" />
      <circle cx="24" cy="28" r="5" fill={color} className={moving ? 'lamp-blink' : undefined} style={{ transition: 'fill 0.6s' }} />
      <circle cx="24" cy="28" r="11" fill={color} opacity="0.18" className={moving ? 'lamp-blink' : undefined} />
    </svg>
  )
}
