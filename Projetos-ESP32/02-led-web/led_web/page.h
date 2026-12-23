#pragma once
// Interface web servida pelo ESP32 (HTML + CSS + JS em um arquivo só).
const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="theme-color" content="#0f1115">
<title>ESP32 LED</title>
<style>
:root{--bg:#0f1115;--card:#1a1d24;--line:#2a2f3a;--txt:#e9ecf1;--mut:#8b93a3;--on:#ffcc33;--ok:#34c759;--bad:#ff453a;--acc:#0a84ff}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;font:16px/1.4 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--txt);
  padding:max(16px,env(safe-area-inset-top)) 16px max(24px,env(safe-area-inset-bottom))}
main{max-width:420px;margin:0 auto;display:grid;gap:14px}
header{display:flex;justify-content:space-between;align-items:center}
h1{font-size:22px;margin:0}
.pill{display:flex;align-items:center;gap:6px;font-size:13px;color:var(--mut);background:var(--card);border:1px solid var(--line);padding:6px 10px;border-radius:99px}
.dot{width:8px;height:8px;border-radius:50%;background:var(--bad)}
.pill.ok .dot{background:var(--ok);box-shadow:0 0 8px var(--ok)}
.card{background:var(--card);border:1px solid var(--line);border-radius:18px;padding:18px}
.led{display:flex;align-items:center;gap:16px}
.bulb{width:64px;height:64px;border-radius:50%;background:#2b2f38;transition:.15s}
.bulb.on{background:var(--on);box-shadow:0 0 28px var(--on)}
.state{font-size:20px;font-weight:600}
.sub{color:var(--mut);font-size:14px}
.btns{display:grid;grid-template-columns:repeat(3,1fr);gap:10px}
button{font:inherit;font-weight:600;color:var(--txt);background:#242833;border:1px solid var(--line);border-radius:14px;padding:16px 0;cursor:pointer}
button:active{transform:scale(.97)}
button.sel{background:var(--acc);border-color:var(--acc)}
label{display:flex;justify-content:space-between;margin-bottom:12px}
input[type=range]{width:100%;accent-color:var(--acc);height:28px}
.hint{display:flex;justify-content:space-between;color:var(--mut);font-size:12px}
footer{color:var(--mut);font-size:12px;text-align:center}
</style>
</head>
<body>
<main>
  <header><h1>LED GPIO 23</h1><div id="conn" class="pill"><span class="dot"></span><span id="connTxt">Conectando…</span></div></header>
  <section class="card led" aria-live="polite">
    <div id="bulb" class="bulb" role="img" aria-label="Estado do LED"></div>
    <div><div id="state" class="state">—</div><div id="mode" class="sub">Modo: —</div></div>
  </section>
  <section class="card btns">
    <button data-m="on">Ligar</button><button data-m="off">Desligar</button><button data-m="blink">Piscar</button>
  </section>
  <section class="card">
    <label for="spd"><span>Velocidade da piscada</span><b id="spdTxt">—</b></label>
    <input id="spd" type="range" min="100" max="2000" step="50" value="1000">
    <div class="hint"><span>Rápido</span><span>Lento</span></div>
  </section>
  <footer id="info">—</footer>
</main>
<script>
const $=id=>document.getElementById(id), spd=$('spd');
const NAMES={on:'Ligado',off:'Desligado',blink:'Piscando'};
let dragging=false;
function render(s){
  $('bulb').classList.toggle('on',s.led);
  $('state').textContent=s.led?'Aceso':'Apagado';
  $('mode').textContent='Modo: '+NAMES[s.mode];
  document.querySelectorAll('button[data-m]').forEach(b=>b.classList.toggle('sel',b.dataset.m===s.mode));
  if(!dragging){spd.value=s.ms;$('spdTxt').textContent=s.ms+' ms'}
  $('info').textContent=`IP ${s.ip} · sinal ${s.rssi} dBm · ligado há ${s.uptime}s`;
}
function online(ok){$('conn').classList.toggle('ok',ok);$('connTxt').textContent=ok?'ESP32 online':'ESP32 offline'}
async function call(path,opt){
  try{const r=await fetch(path,{...opt,signal:AbortSignal.timeout(2500)});if(!r.ok)throw 0;render(await r.json());online(true)}
  catch(e){online(false)}
}
document.querySelectorAll('button[data-m]').forEach(b=>b.onclick=()=>call('/api/mode?m='+b.dataset.m,{method:'POST'}));
spd.oninput=()=>{dragging=true;$('spdTxt').textContent=spd.value+' ms'};
spd.onchange=()=>{dragging=false;call('/api/speed?ms='+spd.value,{method:'POST'})};
call('/api/state');setInterval(()=>call('/api/state'),500);
</script>
</body>
</html>)HTML";
