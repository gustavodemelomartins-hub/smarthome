import { defineConfig } from 'vite'
import react from '@vitejs/plugin-react'
import tailwindcss from '@tailwindcss/vite'

// base = nome do repositório para o GitHub Pages
export default defineConfig({
  base: '/smarthome/',
  plugins: [react(), tailwindcss()],
})
