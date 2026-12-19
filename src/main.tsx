import { StrictMode } from 'react'
import { createRoot } from 'react-dom/client'
import { App } from './App'
import { SimulatedGateDriver } from './devices/gate/simulatedGateDriver'
import './index.css'

// Ponto único de troca: no futuro, `new Esp32GateDriver(...)` entra aqui.
const POSITION_KEY = 'smarthome.sim.position'
const driver = new SimulatedGateDriver(localStorage.getItem(POSITION_KEY) === '1' ? 1 : 0)
driver.subscribe(({ sensors }) => {
  if (sensors.closedLimit) localStorage.setItem(POSITION_KEY, '0')
  if (sensors.openLimit) localStorage.setItem(POSITION_KEY, '1')
})

createRoot(document.getElementById('root')!).render(
  <StrictMode>
    <App driver={driver} />
  </StrictMode>,
)

if ('serviceWorker' in navigator && import.meta.env.PROD) {
  addEventListener('load', () => navigator.serviceWorker.register(`${import.meta.env.BASE_URL}sw.js`))
}
