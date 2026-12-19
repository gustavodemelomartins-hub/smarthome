import type { ActivityEntry } from '../core/activityLog'
import type { GateConnection } from '../devices/gate/types'
import { LINK_COLOR, LINK_LABEL } from './gatePresentation'

const TONE: Record<ActivityEntry['tone'], string> = {
  neutral: 'var(--color-mist)',
  info: 'var(--color-accent)',
  success: 'var(--color-ok)',
  warning: 'var(--color-warn)',
}

const fmt = new Intl.DateTimeFormat('pt-BR', { day: '2-digit', month: '2-digit', hour: '2-digit', minute: '2-digit' })

interface Props {
  connection: GateConnection
  activities: ActivityEntry[]
}

export function StatusDetails({ connection, activities }: Props) {
  const recent = activities.slice(0, 5)
  return (
    <div className="space-y-7 px-2 text-[14px]">
      <dl className="space-y-2.5">
        <Row label="Conexão" value={`${LINK_LABEL[connection.link]} · simulada`} color={LINK_COLOR[connection.link]} />
        <Row label="Dispositivo ESP32" value={`${LINK_LABEL[connection.device]} · simulado`} color={LINK_COLOR[connection.device]} />
      </dl>

      <section>
        <h3 className="mb-3 text-[13px] font-semibold uppercase tracking-[0.12em] text-mist">Atividades recentes</h3>
        {recent.length === 0 ? (
          <p className="text-white/40">Nenhuma atividade ainda.</p>
        ) : (
          <ul className="space-y-2.5">
            {recent.map((a) => (
              <li key={a.id} className="fade-up flex items-center gap-3">
                <span className="size-1.5 shrink-0 rounded-full" style={{ background: TONE[a.tone] }} />
                <span className="flex-1 text-white/85">{a.text}</span>
                <time dateTime={new Date(a.at).toISOString()} className="tabular-nums text-white/40">
                  {fmt.format(a.at)}
                </time>
              </li>
            ))}
          </ul>
        )}
      </section>
    </div>
  )
}

function Row({ label, value, color }: { label: string; value: string; color: string }) {
  return (
    <div className="flex items-center justify-between">
      <dt className="text-white/50">{label}</dt>
      <dd className="flex items-center gap-2 text-white/85">
        <span className="size-1.5 rounded-full transition-colors duration-500" style={{ background: color }} />
        {value}
      </dd>
    </div>
  )
}
