import type { GateState, LinkStatus } from '../devices/gate/types'

export const STATE_COLOR: Record<GateState, string> = {
  closed: 'var(--color-ok)',
  opening: 'var(--color-warn)',
  open: 'var(--color-warn)',
  closing: 'var(--color-warn)',
  unknown: 'var(--color-warn)',
  disconnected: 'var(--color-mist)',
}

export const STATE_LABEL: Record<GateState, string> = {
  closed: 'Fechado',
  opening: 'Abrindo',
  open: 'Aberto',
  closing: 'Fechando',
  unknown: 'Posição desconhecida',
  disconnected: 'Desconectado',
}

export const BUTTON_LABEL: Record<GateState, string> = {
  closed: 'Abrir portão',
  opening: 'Abrindo...',
  open: 'Fechar portão',
  closing: 'Fechando...',
  unknown: 'Acionar portão',
  disconnected: 'Sem conexão',
}

export const LINK_LABEL: Record<LinkStatus, string> = {
  online: 'Online',
  connecting: 'Reconectando',
  offline: 'Offline',
}

export const LINK_COLOR: Record<LinkStatus, string> = {
  online: 'var(--color-ok)',
  connecting: 'var(--color-warn)',
  offline: 'var(--color-mist)',
}
