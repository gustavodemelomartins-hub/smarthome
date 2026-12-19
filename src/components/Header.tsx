import type { LinkStatus } from '../devices/gate/types'
import { LINK_COLOR, LINK_LABEL } from './gatePresentation'

interface Props {
  connection: LinkStatus
  onSecretTap: () => void
}

export function Header({ connection, onSecretTap }: Props) {
  return (
    <header className="flex items-start justify-between">
      <div>
        {/* Toque 5x em "SmartHome" abre o modo de desenvolvimento (útil no app instalado, sem barra de endereço). */}
        <p className="flex items-center gap-2 text-[13px] font-semibold uppercase tracking-[0.14em] text-mist">
          <span onClick={onSecretTap}>SmartHome</span>
          <span className="rounded-full bg-warn/15 px-2 py-0.5 text-[10px] tracking-[0.1em] text-warn">Demo</span>
        </p>
        <h1 className="mt-1 text-[26px] min-[360px]:text-[30px] font-bold leading-tight tracking-tight">Minha residência</h1>
      </div>
      <div
        className="mt-1 flex items-center gap-2 rounded-full bg-graphite-800 px-3 py-1.5 text-[13px] font-medium text-white/80"
        aria-label={`Conexão: ${LINK_LABEL[connection]}`}
      >
        <span
          className={`size-2 rounded-full transition-colors duration-500 ${connection === 'connecting' ? 'lamp-blink' : ''}`}
          style={{ background: LINK_COLOR[connection] }}
        />
        {LINK_LABEL[connection]}
      </div>
    </header>
  )
}
