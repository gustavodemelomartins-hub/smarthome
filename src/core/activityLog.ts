import { useCallback, useState } from 'react'

export type ActivityTone = 'neutral' | 'success' | 'warning' | 'info'

export interface ActivityEntry {
  id: string
  at: number
  text: string
  tone: ActivityTone
}

const KEY = 'smarthome.activity.v1'
const MAX = 20

export function loadActivities(): ActivityEntry[] {
  try {
    const parsed = JSON.parse(localStorage.getItem(KEY) ?? '[]')
    return Array.isArray(parsed) ? parsed.filter((e) => typeof e?.text === 'string' && typeof e?.at === 'number') : []
  } catch {
    return []
  }
}

function saveActivities(list: ActivityEntry[]) {
  try {
    localStorage.setItem(KEY, JSON.stringify(list))
  } catch {
    // Armazenamento cheio ou bloqueado (aba privada): histórico fica só na memória.
  }
}

export function useActivityLog() {
  const [entries, setEntries] = useState(loadActivities)

  const log = useCallback((text: string, tone: ActivityTone = 'neutral') => {
    setEntries((prev) => {
      const next = [{ id: crypto.randomUUID(), at: Date.now(), text, tone }, ...prev].slice(0, MAX)
      saveActivities(next)
      return next
    })
  }, [])

  const clear = useCallback(() => {
    saveActivities([])
    setEntries([])
  }, [])

  return { entries, log, clear }
}
