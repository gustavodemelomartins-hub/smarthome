// Gera os ícones PNG do PWA (iOS não aceita SVG em apple-touch-icon). Sem dependências.
// Uso: node scripts/make-icons.mjs
import { writeFileSync } from 'node:fs'
import { deflateSync } from 'node:zlib'

const BG = [0x1f, 0x1f, 0x22]
const BLUE = [0x0a, 0x84, 0xff]

// Mesma geometria de public/icon.svg (espaço 512x512).
const bars = [
  [112, 150, 288, 22],
  [112, 340, 288, 22],
  ...[136, 186, 236, 286, 336].map((x) => [x, 172, 22, 168]),
]

const inRoundRect = (px, py, x, y, w, h, r) => {
  const cx = Math.min(Math.max(px, x + r), x + w - r)
  const cy = Math.min(Math.max(py, y + r), y + h - r)
  return (px - cx) ** 2 + (py - cy) ** 2 <= r * r && px >= x && px <= x + w && py >= y && py <= y + h
}

function render(size, { corner, scale }) {
  const SS = 4 // supersampling para bordas suaves
  const raw = Buffer.alloc(size * (size * 4 + 1))
  for (let y = 0; y < size; y++) {
    raw[y * (size * 4 + 1)] = 0
    for (let x = 0; x < size; x++) {
      let bg = 0, fg = 0
      for (let sy = 0; sy < SS; sy++) for (let sx = 0; sx < SS; sx++) {
        const u = ((x + (sx + 0.5) / SS) / size) * 512
        const v = ((y + (sy + 0.5) / SS) / size) * 512
        if (!inRoundRect(u, v, 0, 0, 512, 512, corner)) continue
        // Conteúdo reduzido em torno do centro (zona segura do ícone maskable).
        const gu = 256 + (u - 256) / scale, gv = 256 + (v - 256) / scale
        if (bars.some(([bx, by, bw, bh]) => inRoundRect(gu, gv, bx, by, bw, bh, 11))) fg++
        else bg++
      }
      const n = SS * SS, a = (bg + fg) / n
      const o = y * (size * 4 + 1) + 1 + x * 4
      for (let c = 0; c < 3; c++) raw[o + c] = bg + fg ? Math.round((BG[c] * bg + BLUE[c] * fg) / (bg + fg)) : 0
      raw[o + 3] = Math.round(a * 255)
    }
  }
  return png(size, raw)
}

function png(size, raw) {
  const crcTable = Array.from({ length: 256 }, (_, n) => {
    let c = n
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1
    return c >>> 0
  })
  const crc = (buf) => {
    let c = 0xffffffff
    for (const b of buf) c = crcTable[(c ^ b) & 0xff] ^ (c >>> 8)
    return (c ^ 0xffffffff) >>> 0
  }
  const chunk = (type, data) => {
    const len = Buffer.alloc(4); len.writeUInt32BE(data.length)
    const td = Buffer.concat([Buffer.from(type), data])
    const c = Buffer.alloc(4); c.writeUInt32BE(crc(td))
    return Buffer.concat([len, td, c])
  }
  const ihdr = Buffer.alloc(13)
  ihdr.writeUInt32BE(size, 0); ihdr.writeUInt32BE(size, 4)
  ihdr[8] = 8; ihdr[9] = 6 // 8 bits, RGBA
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk('IHDR', ihdr),
    chunk('IDAT', deflateSync(raw)),
    chunk('IEND', Buffer.alloc(0)),
  ])
}

const out = new URL('../public/', import.meta.url)
writeFileSync(new URL('icon-192.png', out), render(192, { corner: 112, scale: 1 }))
writeFileSync(new URL('icon-512.png', out), render(512, { corner: 112, scale: 1 }))
// iOS e maskable: fundo cheio (o sistema aplica a máscara).
writeFileSync(new URL('apple-touch-icon.png', out), render(180, { corner: 0, scale: 1 }))
writeFileSync(new URL('icon-maskable-512.png', out), render(512, { corner: 0, scale: 0.8 }))
console.log('ícones gerados em public/')
