import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest'
import { deriveGateState } from './deriveState'
import { SimulatedGateDriver, TRAVEL_MS } from './simulatedGateDriver'
import { COMMAND_TTL_MS, type GateCommand, type GateSnapshot } from './types'

const online = { link: 'online', device: 'online' } as const
const sensors = { closedLimit: false, openLimit: false, motion: null, position: null, photocellBlocked: false }
const snap = (s: Partial<GateSnapshot['sensors']>, c: Partial<GateSnapshot['connection']> = {}): GateSnapshot => ({
  sensors: { ...sensors, ...s },
  connection: { ...online, ...c },
})
const cmd = (): GateCommand => ({ id: 'c1', type: 'trigger', issuedAt: Date.now(), expiresAt: Date.now() + COMMAND_TTL_MS })
const state = (d: SimulatedGateDriver) => deriveGateState(d.getSnapshot())

describe('deriveGateState', () => {
  it('usa os sensores, não o comando', () => {
    expect(deriveGateState(snap({ closedLimit: true }))).toBe('closed')
    expect(deriveGateState(snap({ openLimit: true }))).toBe('open')
    expect(deriveGateState(snap({ motion: 'opening' }))).toBe('opening')
    expect(deriveGateState(snap({ motion: 'closing' }))).toBe('closing')
    expect(deriveGateState(snap({}))).toBe('unknown')
    expect(deriveGateState(snap({ closedLimit: true, openLimit: true }))).toBe('unknown')
  })

  it('conexão ou ESP32 fora = desconectado', () => {
    expect(deriveGateState(snap({ closedLimit: true }, { link: 'offline' }))).toBe('disconnected')
    expect(deriveGateState(snap({ closedLimit: true }, { device: 'connecting' }))).toBe('disconnected')
  })
})

describe('SimulatedGateDriver', () => {
  let d: SimulatedGateDriver
  beforeEach(() => {
    vi.useFakeTimers()
    d = new SimulatedGateDriver()
  })
  afterEach(() => {
    d.dispose()
    vi.useRealTimers()
  })

  it('abre em ~8s e depois fecha', async () => {
    expect(state(d)).toBe('closed')
    const ack = d.sendCommand(cmd())
    await vi.advanceTimersByTimeAsync(300)
    expect(await ack).toEqual({ commandId: 'c1', status: 'accepted' })
    expect(state(d)).toBe('opening')
    await vi.advanceTimersByTimeAsync(TRAVEL_MS / 2)
    const mid = d.getSnapshot().sensors.position!
    expect(mid).toBeGreaterThan(0.2)
    expect(mid).toBeLessThan(0.8)
    await vi.advanceTimersByTimeAsync(TRAVEL_MS / 2 + 100)
    expect(state(d)).toBe('open')

    void d.sendCommand(cmd())
    await vi.advanceTimersByTimeAsync(300 + TRAVEL_MS + 100)
    expect(state(d)).toBe('closed')
  })

  it('rejeita comando duplicado durante o movimento', async () => {
    void d.sendCommand(cmd())
    await vi.advanceTimersByTimeAsync(1000)
    const dup = d.sendCommand(cmd())
    await vi.advanceTimersByTimeAsync(300)
    expect((await dup).status).toBe('rejected')
    expect(state(d)).toBe('opening')
  })

  it('descarta comando expirado', async () => {
    const ack = d.sendCommand({ ...cmd(), expiresAt: Date.now() + 100 })
    await vi.advanceTimersByTimeAsync(300)
    expect((await ack).status).toBe('expired')
    expect(state(d)).toBe('closed')
  })

  it('sem conexão: comando sem resposta e estado congelado até reconectar', async () => {
    void d.sendCommand(cmd())
    await vi.advanceTimersByTimeAsync(300)
    d.setLinkOnline(false)
    expect(state(d)).toBe('disconnected')
    const frozen = d.getSnapshot().sensors
    await vi.advanceTimersByTimeAsync(2000)
    expect(d.getSnapshot().sensors).toBe(frozen)

    const ack = d.sendCommand(cmd())
    await vi.advanceTimersByTimeAsync(1600)
    expect((await ack).status).toBe('timeout')

    // O portão físico terminou de abrir enquanto o app estava sem link.
    await vi.advanceTimersByTimeAsync(TRAVEL_MS)
    d.setLinkOnline(true)
    expect(d.getSnapshot().connection.link).toBe('connecting')
    await vi.advanceTimersByTimeAsync(1000)
    expect(state(d)).toBe('open')
  })

  it('posição desconhecida: acionar leva ao fechamento', async () => {
    d.setUnknownPosition()
    expect(state(d)).toBe('unknown')
    expect(d.getSnapshot().sensors.position).toBeNull()
    void d.sendCommand(cmd())
    await vi.advanceTimersByTimeAsync(300)
    expect(state(d)).toBe('closing')
    await vi.advanceTimersByTimeAsync(TRAVEL_MS)
    expect(state(d)).toBe('closed')
  })
})
