#pragma once
// Central SmartHome servida pelo ESP32 (HTML + CSS + JS em um arquivo só).
const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="SmartHome">
<meta name="theme-color" content="#0e1014">
<title>SmartHome</title>
<style>
:root{--bg:#0e1014;--card:#171a20;--line:#262a33;--txt:#eef0f4;--mut:#8a92a2;--on:#ffcc33;--ok:#34c759;--bad:#ff453a;--acc:#0a84ff;--warn:#ff9f0a}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;font:16px/1.4 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--txt);
  padding:max(16px,env(safe-area-inset-top)) 16px max(24px,env(safe-area-inset-bottom))}
main{max-width:460px;margin:0 auto;display:grid;gap:14px}
header{display:flex;justify-content:space-between;align-items:center;padding:4px 2px 6px}
h1{font-size:26px;margin:0;letter-spacing:-.02em}
h2{font-size:17px;margin:0}
.pill{display:flex;align-items:center;gap:6px;font-size:13px;color:var(--mut);background:var(--card);border:1px solid var(--line);padding:6px 11px;border-radius:99px}
.dot{width:8px;height:8px;border-radius:50%;background:var(--bad)}
.pill.ok .dot{background:var(--ok);box-shadow:0 0 8px var(--ok)}
.card{background:var(--card);border:1px solid var(--line);border-radius:20px;padding:18px;display:grid;gap:16px;transition:opacity .2s}
body.off .card{opacity:.45;pointer-events:none}
.head{display:flex;justify-content:space-between;align-items:center}
.chip{font-size:12px;color:var(--mut);border:1px solid var(--line);padding:3px 9px;border-radius:99px}
.row{display:flex;align-items:center;gap:16px}
.bulb{width:56px;height:56px;border-radius:50%;background:#2a2e37;transition:.15s;flex:none}
.bulb.on{background:var(--on);box-shadow:0 0 26px var(--on)}
.big{font-size:20px;font-weight:600}
.sub{color:var(--mut);font-size:13px}
.btns{display:grid;grid-template-columns:repeat(var(--n,3),1fr);gap:10px}
button{font:inherit;font-weight:600;color:var(--txt);background:#22262f;border:1px solid var(--line);border-radius:14px;padding:15px 0;cursor:pointer}
button:active{transform:scale(.97)}
.huge{padding:30px 0;font-size:22px;background:var(--acc);border-color:var(--acc)}
button:disabled{opacity:.5;cursor:default}
button.sel{background:var(--acc);border-color:var(--acc)}
label{display:flex;justify-content:space-between;font-size:15px;margin-bottom:8px}
input[type=range]{width:100%;accent-color:var(--acc);height:28px;margin:0}
.hint{display:flex;justify-content:space-between;color:var(--mut);font-size:12px}
svg{width:100%;max-width:320px;height:auto;display:block;margin:0 auto}
#arm{transform-origin:50px 128px;transition:transform .5s linear}
.note{font-size:12px;color:var(--warn)}
#gateCtl{display:grid;gap:16px;transition:opacity .2s}
#calBox:not([hidden]){display:grid;gap:12px}
.halt{background:var(--bad);border-color:var(--bad)}
.lock{opacity:.35;pointer-events:none}
.armbtn{padding:10px 14px;font-size:14px;flex:none}
.armbtn.on{background:var(--bad);border-color:var(--bad)}
footer{color:var(--mut);font-size:12px;text-align:center}
</style>
</head>
<body class="off">
<main>
  <header><h1>SmartHome</h1><div class="pill"><span class="dot"></span><span data-conn>Conectando…</span></div></header>

  <section class="card" aria-labelledby="t3">
    <div class="head"><h2 id="t3">Iluminação RGB</h2><div class="pill"><span class="dot"></span><span data-conn>Conectando…</span></div></div>
    <button id="rgbBtn" class="huge">Alterar efeito</button>
    <div class="sub" aria-live="polite">Acionamentos confirmados: <b id="rgbCount">—</b></div>
  </section>

  <section class="card" aria-labelledby="t1">
    <div class="head"><h2 id="t1">Iluminação</h2><span class="chip">LED · GPIO 23</span></div>
    <div class="row" aria-live="polite">
      <div id="bulb" class="bulb" role="img" aria-label="Estado do LED"></div>
      <div><div id="ledState" class="big">—</div><div id="ledMode" class="sub">Modo: —</div></div>
    </div>
    <div class="btns"><button data-m="on">Ligar</button><button data-m="off">Desligar</button><button data-m="blink">Piscar</button></div>
    <div>
      <label for="spd"><span>Velocidade da piscada</span><b id="spdTxt">—</b></label>
      <input id="spd" type="range" min="100" max="2000" step="50" value="1000">
      <div class="hint"><span>Rápido</span><span>Lento</span></div>
    </div>
  </section>

  <section class="card" aria-labelledby="t2">
    <div class="head"><h2 id="t2">Portão experimental</h2><span class="chip">Servo · GPIO 18</span></div>
    <svg viewBox="0 0 240 150" role="img" aria-label="Posição comandada do portão">
      <line x1="8" y1="142" x2="232" y2="142" stroke="#2f3440" stroke-width="2"/>
      <path d="M50 128 L175 128 A125 125 0 0 0 50 3" fill="none" stroke="#2f3440" stroke-dasharray="4 6"/>
      <rect x="180" y="116" width="8" height="26" rx="2" fill="#2f3440"/>
      <g id="arm">
        <rect x="50" y="122" width="125" height="12" rx="6" fill="#e9ecf1"/>
        <path d="M74 122h12l-8 12H66zM100 122h12l-8 12h-12zM126 122h12l-8 12h-12zM152 122h12l-8 12h-12z" fill="#ff453a"/>
      </g>
      <rect x="36" y="112" width="28" height="30" rx="6" fill="#3a404d"/>
      <circle cx="50" cy="128" r="5" fill="#8a92a2"/>
    </svg>
    <div class="head" aria-live="polite">
      <div><div id="gateState" class="big">—</div><div id="gateSub" class="sub">Posição comandada: —</div></div>
      <button id="armBtn" class="armbtn">Ativar servo</button>
    </div>
    <div class="sub">Limites: <b id="gLim">—</b> · Velocidade: <b id="gVel">—</b> · Ciclos: <b id="gCyc">—</b></div>
    <button data-g="halt" class="halt">Parar imediatamente</button>
    <div id="gateCtl" class="lock">
      <div class="btns"><button data-g="close">Fechar</button><button data-g="stop">Parar</button><button data-g="open">Abrir</button></div>
      <div>
        <label for="ang"><span>Ângulo manual</span><b id="angTxt">—</b></label>
        <input id="ang" type="range" min="45" max="135" step="1" value="90">
        <div class="hint"><span id="angMin">—</span><span id="angMax">—</span></div>
      </div>
      <div>
        <label for="pct"><span>Velocidade do movimento</span><b id="pctTxt">—</b></label>
        <input id="pct" type="range" min="1" max="100" step="1" value="5">
        <div class="hint"><span>Lento</span><span>Direto</span></div>
      </div>
      <div>
        <div class="sub" style="margin-bottom:8px">Testes de desempenho</div>
        <div class="btns" style="--n:2"><button data-g="center">Centralizar</button><button id="maxBtn">Velocidade máxima</button><button data-g="sweep">Curso máximo calibrado</button><button data-g="loop">Movimento contínuo</button></div>
      </div>
      <button id="calBtn">Calibrar limites</button>
      <div id="calBox" hidden>
        <div class="btns" style="--n:4"><button data-jog="-5">−5°</button><button data-jog="-1">−1°</button><button data-jog="1">+1°</button><button data-jog="5">+5°</button></div>
        <div class="btns"><button data-lim="min">Salvar mínimo</button><button data-lim="max">Salvar máximo</button><button data-lim="reset">Voltar a 45–135</button></div>
        <div class="note">Avance aos poucos. Se o servo zumbir ou travar, volte alguns graus antes de salvar.</div>
      </div>
    </div>
    <div class="note">⚠︎ Mostra a posição <b>comandada</b> ao servo. Sem sensor de posição, o movimento real não é confirmado. O servo começa desativado e volta a desativado a cada reinício.</div>
  </section>

  <section class="card" aria-labelledby="t4">
    <div class="head"><h2 id="t4">Modo Dança</h2><span id="dState" class="chip">—</span></div>
    <div class="btns" style="--n:2"><button id="dStart">Iniciar Dança</button><button id="dStop">Parar</button></div>
    <div>
      <div class="sub" style="margin-bottom:8px">Participam da dança</div>
      <div class="btns"><button data-use="useServo">Servo</button><button data-use="useLed">LED</button><button data-use="useRelay">Relé RGB</button></div>
    </div>
    <div class="sub" aria-live="off"><div>Servo: <b id="dServo">—</b></div><div>LED: <b id="dLed">—</b></div><div>Relé RGB: <b id="dRelay">—</b></div></div>
    <div><label for="d-speed"><span>Velocidade geral</span><b></b></label><input id="d-speed" data-d="speed" type="range" min="1" max="100"></div>
    <div><label for="d-servo"><span>Velocidade do servo</span><b></b></label><input id="d-servo" data-d="servo" type="range" min="1" max="100"></div>
    <div><label for="d-amp"><span>Amplitude do servo</span><b></b></label><input id="d-amp" data-d="amp" type="range" min="5" max="45"></div>
    <div><label for="d-led"><span>Piscadas do LED</span><b></b></label><input id="d-led" data-d="led" type="range" min="1" max="10"></div>
    <div>
      <label for="d-relay"><span>Troca de efeito RGB</span><b></b></label><input id="d-relay" data-d="relay" type="range" min="1" max="8">
      <div class="hint"><span>Mais trocas</span><span>Menos trocas</span></div>
    </div>
    <div class="note">⚠︎ Só na bancada, sem o motor do portão. Para o servo ir ao máximo, deixe a velocidade geral e a do servo em 100%. O relé dá pulsos com no mínimo 2 s de intervalo. A dança para se o ESP32 perder o Wi-Fi.</div>
  </section>

  <footer id="info">—</footer>
</main>
<script>
const $=id=>document.getElementById(id), spd=$('spd'), ang=$('ang'), pct=$('pct');
const NAMES={on:'Ligado',off:'Desligado',blink:'Piscando'};
let dragSpd=false, dragAng=false, dragPct=false, armed=false, rgbLock=500, dance=null, dragD=null, calib=false, gate=null;
const pctText=v=>v>=100?'100% · direto':v+'%';
function render(s){
  $('bulb').classList.toggle('on',s.led);
  $('ledState').textContent=s.led?'Aceso':'Apagado';
  $('ledMode').textContent='Modo: '+NAMES[s.mode];
  document.querySelectorAll('[data-m]').forEach(b=>b.classList.toggle('sel',b.dataset.m===s.mode));
  if(!dragSpd){spd.value=s.ms;$('spdTxt').textContent=s.ms+' ms'}
  $('rgbCount').textContent=s.rgb.count;rgbLock=s.rgb.lock;
  const g=s.gate, moving=g.angle!==g.target;
  armed=g.armed;
  // Visual: mínimo = braço deitado, máximo = braço em pé; na calibração pode passar um pouco disso.
  $('arm').style.transform=`rotate(${-(g.angle-g.min)*90/(g.max-g.min)}deg)`;
  $('gateState').textContent=!g.armed?'Servo desativado':moving?(g.target>g.angle?'Abrindo…':'Fechando…'):g.angle===g.max?'Aberto':g.angle===g.min?'Fechado':`Parado em ${g.angle}°`;
  $('gateSub').textContent=`Posição comandada: ${g.angle}°`+(moving?` → ${g.target}°`:'');
  if(g.armed&&(g.calib||g.sweep))$('gateState').textContent=g.calib?'Calibrando':g.sweep===1?'Curso calibrado':'Movimento contínuo';
  $('gLim').textContent=`${g.min}° a ${g.max}°`;$('gCyc').textContent=g.cycles;
  $('gVel').textContent=g.pct+'%';
  ang.min=g.min;ang.max=g.max;$('angMin').textContent=g.min+'° fechado';$('angMax').textContent=g.max+'° aberto';
  document.querySelector('[data-g=loop]').classList.toggle('sel',g.sweep===2);
  document.querySelector('[data-g=sweep]').classList.toggle('sel',g.sweep===1);
  $('maxBtn').classList.toggle('sel',g.pct===100);
  calib=g.calib;$('calBox').hidden=!calib;$('calBtn').textContent=calib?'Concluir calibração':'Calibrar limites';$('calBtn').classList.toggle('sel',calib);
  gate=g;$('d-amp').max=Math.ceil((g.max-g.min)/2);
  $('armBtn').textContent=g.armed?'Desativar servo':'Ativar servo';
  $('armBtn').classList.toggle('on',g.armed);
  $('gateCtl').classList.toggle('lock',!g.armed);
  document.querySelector('[data-g=open]').classList.toggle('sel',g.target===g.max);
  document.querySelector('[data-g=close]').classList.toggle('sel',g.target===g.min);
  if(!dragAng){ang.value=g.target;$('angTxt').textContent=g.target+'°'}
  if(!dragPct){pct.value=g.pct;$('pctTxt').textContent=pctText(g.pct)}
  const d=s.dance;
  dance=d;
  $('dState').textContent=d.on?'Dançando':'Parado';
  $('dStart').classList.toggle('sel',d.on);
  document.querySelectorAll('[data-use]').forEach(b=>{const on=!!d[b.dataset.use];b.classList.toggle('sel',on);b.setAttribute('aria-pressed',on)});
  $('dServo').textContent=!g.armed?'desativado':g.angle+'°'+(d.on&&d.useServo?' · dançando':'');
  $('dLed').textContent=(s.led?'aceso':'apagado')+(d.on&&d.useLed?' · dançando':'');
  $('dRelay').textContent=s.rgb.count+' acionamentos'+(d.on&&d.useRelay?' · dançando':'');
  document.querySelectorAll('[data-d]').forEach(i=>{if(i!==dragD)i.value=d[i.dataset.d]});
  danceText();
  $('info').textContent=`IP ${s.ip} · sinal ${s.rssi} dBm · ligado há ${s.uptime}s`;
}
// Tempos calculados com os valores na tela, inclusive enquanto o dedo arrasta.
function danceText(){
  const v=k=>+$('d-'+k).value, half=dance.half/1000/(v('speed')/100), sec=x=>x.toFixed(1).replace('.',',')+' s';
  const T={speed:v('speed')+'%',servo:v('servo')+'% (com a geral: '+Math.max(1,Math.floor(v('servo')*v('speed')/100))+'%)',amp:v('amp')>=(gate.max-gate.min)/2?'curso todo':'±'+v('amp')+'°',led:v('led')+' por ciclo de '+sec(half*2),relay:'a cada '+sec(half*v('relay'))};
  for(const k in T)document.querySelector(`label[for=d-${k}] b`).textContent=T[k];
}
function online(ok){document.body.classList.toggle('off',!ok);document.querySelectorAll('.pill').forEach(p=>p.classList.toggle('ok',ok));document.querySelectorAll('[data-conn]').forEach(t=>t.textContent=ok?'ESP32 online':'ESP32 offline')}
async function call(path,post){
  let r;
  try{r=await fetch(path,{method:post?'POST':'GET',signal:AbortSignal.timeout(2500)})}catch(e){online(false);return}
  online(true);
  if(r.ok)render(await r.json());else{alert(await r.text());call('/api/state')}  // recusado pelo ESP32 (ex.: servo desativado)
}
// Fica bloqueado até a trava do firmware vencer: toque duplo não vira dois acionamentos.
$('rgbBtn').onclick=async()=>{
  $('rgbBtn').disabled=true;
  await call('/api/rgb/press',1);
  setTimeout(()=>$('rgbBtn').disabled=false,rgbLock);
};
document.querySelectorAll('[data-d]').forEach(i=>{
  i.oninput=()=>{dragD=i;if(dance)danceText()};
  i.onchange=()=>{dragD=null;call(`/api/dance?${i.dataset.d}=${i.value}`,1)};
});
document.querySelectorAll('[data-use]').forEach(b=>b.onclick=()=>call(`/api/dance?${b.dataset.use}=${dance[b.dataset.use]?0:1}`,1));
$('dStop').onclick=()=>call('/api/dance?on=0',1);
$('dStart').onclick=()=>{
  if(armed||!dance.useServo||confirm('Iniciar a dança?\n\nO servo será ativado e o primeiro movimento, até o centro, pode ser rápido. Confirme que o eixo está livre e sem carga.'))call('/api/dance?on=1',1);
};
$('armBtn').onclick=()=>{
  if(armed)return call('/api/gate/arm?on=0',1);
  if(confirm('Ativar o servo?\n\nEle vai para a posição comandada atual imediatamente. Confirme que a montagem está segura e sem carga.'))call('/api/gate/arm?on=1',1);
};
pct.oninput=()=>{dragPct=true;$('pctTxt').textContent=pctText(+pct.value)};
pct.onchange=()=>{dragPct=false;call('/api/gate/speed?pct='+pct.value,1)};
$('maxBtn').onclick=()=>call('/api/gate/speed?pct=100',1);
$('calBtn').onclick=()=>{
  if(calib)return call('/api/gate/calib?on=0',1);
  if(confirm('Entrar na calibração?\n\nNela o servo pode passar dos limites atuais, em passos de 1° ou 5°.'))call('/api/gate/calib?on=1',1);
};
document.querySelectorAll('[data-jog]').forEach(b=>b.onclick=()=>call('/api/gate?jog='+b.dataset.jog,1));
document.querySelectorAll('[data-lim]').forEach(b=>b.onclick=()=>{
  const k=b.dataset.lim, what=k==='reset'?'Voltar os limites para 45° a 135°?':`Salvar ${gate.angle}° como limite ${k==='min'?'mínimo':'máximo'}?\n\nTodas as funções, inclusive a dança, passam a usar esse limite. Confirme que o servo não está forçando.`;
  if(confirm(what))call('/api/gate/limit?set='+k,1);
});
document.querySelectorAll('[data-m]').forEach(b=>b.onclick=()=>call('/api/mode?m='+b.dataset.m,1));
document.querySelectorAll('[data-g]').forEach(b=>b.onclick=()=>call('/api/gate?a='+b.dataset.g,1));
spd.oninput=()=>{dragSpd=true;$('spdTxt').textContent=spd.value+' ms'};
spd.onchange=()=>{dragSpd=false;call('/api/speed?ms='+spd.value,1)};
ang.oninput=()=>{dragAng=true;$('angTxt').textContent=ang.value+'°'};
ang.onchange=()=>{dragAng=false;call('/api/gate?deg='+ang.value,1)};
call('/api/state');setInterval(()=>call('/api/state'),500);
</script>
</body>
</html>)HTML";
