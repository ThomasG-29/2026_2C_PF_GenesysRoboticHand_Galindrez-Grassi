// =====================================================
// PAGINA WEB DEL GUANTE (la sirve el C3 desde su memoria flash)
// La pagina pide /estado cada 500 ms (250 ms calibrando), manda los comandos a
// /cmd?c=... y los botones a /boton?b=parada|home|cal.
// Ver PAGINA WEB en transmisor.cpp
//
// Estetica: la de la documentacion (Presentacion - Genesys Robotic Hand):
// fondo #0E0A0B, tarjetas #1C1315, bordes #3A2428, texto #D6CBCD / #9A8C8F,
// rojos #E0434B / #C0262D. El titulo GENESYS es el logo en Ethnocentric pasado
// a CONTORNO (un solo trazo SVG, fijo): la licencia de la fuente (Typodermic
// Desktop EULA, 2.2 y 4.3) permite usarla como dibujo fijo, pero NO meter el
// archivo de la fuente en una pagina web o en un firmware.
// =====================================================
#pragma once
#include <Arduino.h>

const char PAGINA[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Genesys</title>
<style>
:root{--bg:#0E0A0B;--c:#1C1315;--c2:#26181B;--b:#3A2428;--t:#F4EEEF;--t2:#D6CBCD;--m:#9A8C8F;
--r:#E0434B;--r2:#C0262D;--r3:#7A1F2B;--rl:#F28B90;--ok:#4FD18B;--av:#F2B04B;--er:#FF5A61}
*{box-sizing:border-box}
body{margin:0;font:15px/1.45 "Segoe UI",system-ui,sans-serif;color:var(--t2);min-height:100vh;
background:radial-gradient(1200px 500px at 50% -200px,rgba(224,67,75,.16),transparent 70%),var(--bg)}
header{display:flex;justify-content:space-between;align-items:center;padding:14px 22px;
border-bottom:1px solid var(--b);background:linear-gradient(180deg,rgba(28,19,21,.9),rgba(14,10,11,.6));
box-shadow:0 1px 0 rgba(224,67,75,.25)}
.logo{height:42px;width:auto;display:block}
main{padding:16px;display:grid;grid-template-columns:minmax(0,1fr);gap:14px;max-width:1360px;margin:auto}
.col{display:grid;gap:14px;align-content:start;min-width:0}
.card{min-width:0;background:linear-gradient(180deg,var(--c),#170F11);border:1px solid var(--b);border-radius:14px;padding:14px 16px}
.card h2{font-size:12px;text-transform:uppercase;letter-spacing:.14em;color:var(--r);margin:0 0 10px;font-weight:700}
.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px}
@media(max-width:520px){.grid{grid-template-columns:minmax(0,1fr)}}
.big{font-size:28px;font-weight:600;color:var(--t)}.big .pct{color:var(--t);margin-left:14px;padding-left:14px;border-left:1px solid var(--r)}
.pill{display:inline-block;padding:2px 11px;border-radius:99px;font-size:13px;background:var(--c2);border:1px solid var(--b)}
.ok{color:var(--ok)}.av{color:var(--av)}.er{color:var(--er)}.mn{color:var(--rl)}
.bar{height:8px;background:var(--c2);border-radius:4px;overflow:hidden;margin:8px 0}
.bar i{display:block;height:100%;width:0;background:var(--ok);transition:width .3s}
.row{display:flex;justify-content:space-between;gap:8px;font-size:14px;padding:3px 0;border-bottom:1px solid rgba(58,36,40,.45)}
.row:last-child{border-bottom:0}
.row span:first-child{color:var(--m);flex-shrink:0;max-width:55%}
.row span:last-child{text-align:right;min-width:0}
.sub{font-size:13px;color:var(--m);margin-top:6px}
button{font:inherit;border:1px solid var(--b);border-radius:10px;padding:10px 16px;background:var(--c2);color:var(--t);cursor:pointer;transition:filter .15s,transform .05s}
button:hover{filter:brightness(1.2)}button:active{transform:scale(.98)}
.btns{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:10px}
.btns button{min-width:0;overflow-wrap:anywhere;padding:18px 6px;font-weight:700;letter-spacing:.08em;line-height:1.2}
.btns small{display:block;font-weight:400;letter-spacing:0;font-size:11px;margin-top:4px;opacity:.85}
/* Los tres en reposo: borde rojo. Activos: HOME y CAL rojos; PARADA blanco con brillo rojo */
.btns button{background:transparent;border-color:var(--r);color:var(--rl)}
.btns button.on{background:linear-gradient(180deg,var(--r),var(--r2));border-color:var(--r2);color:#fff;box-shadow:0 0 16px rgba(224,67,75,.45)}
#bParada.on{background:#fff;color:var(--r2);box-shadow:0 0 0 3px var(--r),0 0 18px rgba(224,67,75,.6)}
.sens{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:6px;font-size:13px}
.sens div{background:var(--c2);border:1px solid rgba(58,36,40,.6);border-radius:8px;padding:5px 8px;color:var(--t)}
.sens b{display:block;font-size:11px;color:var(--m);font-weight:400}
#log{background:#0A0708;border:1px solid var(--b);border-radius:10px;height:240px;overflow:auto;font:12px/1.5 ui-monospace,Consolas,monospace;padding:8px 10px;white-space:pre-wrap;word-break:break-word}
#log .mn{color:var(--rl)}#log .er{color:var(--er)}
form{display:flex;gap:8px;margin-top:8px}
input{flex:1;min-width:0;font:inherit;padding:10px;border-radius:10px;border:1px solid var(--b);background:#0A0708;color:var(--t)}
input:focus{outline:1px solid var(--r)}
.help{font-size:12px;color:var(--m);margin-top:6px}
/* Calibracion guiada */
#guia{display:none;grid-column:1/-1;border:1px solid var(--r);padding:20px 22px;
background:radial-gradient(700px 220px at 15% 0,rgba(224,67,75,.22),transparent 70%),linear-gradient(180deg,#24161A,#170F11);
box-shadow:0 0 28px rgba(224,67,75,.18)}
.gtop{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap}
.gtop h2{margin:0}
#gPaso{color:var(--t2);font-size:14px}
.pasos{display:flex;gap:5px;margin:12px 0 4px}
.pasos i{flex:1;height:5px;border-radius:3px;background:var(--c2)}
.pasos i.hecho{background:var(--r3)}.pasos i.ahora{background:var(--r);box-shadow:0 0 8px var(--r)}
#gTitulo{font-size:34px;font-weight:700;color:var(--t);margin:14px 0 4px;line-height:1.15}
#gDetalle{font-size:17px;color:var(--t2)}
.gcuenta{display:flex;align-items:center;gap:16px;margin-top:16px}
#gSeg{font-size:46px;font-weight:700;color:var(--r);min-width:90px;font-variant-numeric:tabular-nums;text-shadow:0 0 16px rgba(224,67,75,.5)}
.gcuenta .bar{flex:1;height:12px;margin:0;border-radius:6px}
.gcuenta .bar i{background:linear-gradient(90deg,var(--r2),var(--r));transition:none}
#gSig{margin-top:12px;font-size:14px;color:var(--m)}
#gBotones{display:none;gap:10px;margin-top:16px}
#gBotones button{padding:12px 22px;font-weight:700}
button.si{background:linear-gradient(180deg,var(--r),var(--r2));border-color:var(--r2);color:#fff}
@media(min-width:1000px){main{grid-template-columns:minmax(0,1fr) minmax(0,1fr)}#log{height:calc(100vh - 560px);min-height:260px}}
.modos{display:flex;align-items:center;gap:8px}.modos span{font-size:11px;text-transform:uppercase;letter-spacing:.14em;color:var(--m);margin-right:4px}
.modos button{padding:8px 18px;font-weight:700;letter-spacing:.08em;background:transparent;border-color:var(--r);color:var(--rl)}
.modos button.on{background:linear-gradient(180deg,var(--r),var(--r2));border-color:var(--r2);color:#fff;box-shadow:0 0 14px rgba(224,67,75,.4)}
.derecha{display:flex;align-items:center;gap:18px}
.card.off{opacity:.32;filter:grayscale(1);pointer-events:none;user-select:none}
.card.off h2::after{content:" · desactivado";color:var(--m);letter-spacing:.06em;text-transform:none;font-weight:400}
.btns button.dis{opacity:.32;filter:grayscale(1);cursor:not-allowed}
</style></head><body>
<header>
<svg class="logo" viewBox="-12 -6 661 99" role="img" aria-label="GENESYS"><defs>
<linearGradient id="lg" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#FFFFFF"/><stop offset="1" stop-color="#CBBFC2"/></linearGradient>
<filter id="brillo" x="-10%" y="-40%" width="120%" height="180%"><feGaussianBlur in="SourceAlpha" stdDeviation="7" result="b"/>
<feFlood flood-color="#E0434B" flood-opacity=".95"/><feComposite in2="b" operator="in" result="g"/>
<feMerge><feMergeNode in="g"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs>
<path filter="url(#brillo)" fill="url(#lg)" d="M44.5,10L92.3,10 78.9,27.4 44.5,27.4C33.3,27.4 24.8,34.3 24.8,43.7 24.8,53.2 32.7,59.5 44.5,59.5L69.7,59.5 69.7,50.6 35.9,50.6 48.7,36.1 90.4,36.1 90.4,76.9 44.5,76.9C21.4,76.9 4.2,62.3 4.2,42.8 4.2,23.6 20.9,10 44.5,10zM102.2,10L179.7,10 166.3,27.4 122.9,27.4 122.9,36 175.8,36 163.8,50.8 122.9,50.8 122.9,59.5 179.8,59.5 166.6,76.9 102.2,76.9 102.2,10zM197.9,8.9C201,8.9,203.4,9.9,206.1,12.4L246.2,49 246.2,10 266,10 266,65.5C266,73.2 261.7,78.1 254.7,78.1 251.6,78.1 249.2,77 246.4,74.4L206.5,38 206.5,76.9 186.6,76.9 186.6,21.5C186.6,13.7,190.9,8.9,197.9,8.9zM278.2,10L355.7,10 342.3,27.4 298.9,27.4 298.9,36 351.8,36 339.8,50.8 298.9,50.8 298.9,59.5 355.8,59.5 342.6,76.9 278.2,76.9 278.2,10zM389.6,10L448.1,10 434.8,27.4 388,27.4C383.7,27.4 381.7,28.8 381.7,31.7 381.7,34.7 383.7,36.1 388,36.1L424.5,36.1C441.1,36.1 449.9,42.8 449.9,55.5 449.9,70.2 441.5,76.9 422.9,76.9L359,76.9 372.3,59.5 423.5,59.5C427.7,59.5 429.6,58.2 429.6,55.2 429.6,52.1 427.6,50.8 423.3,50.8L387.1,50.8C370.8,50.8 361.4,43.4 361.4,30.7 361.4,16.9 370.7,10 389.6,10zM449.2,10L475.7,10 500.7,37.5 525.1,10 550.4,10 510.7,54.7 510.7,76.9 490,76.9 490,54.7 449.2,10zM576.9,10L635.4,10 622.1,27.4 575.3,27.4C571,27.4 569,28.8 569,31.7 569,34.7 571,36.1 575.3,36.1L611.8,36.1C628.4,36.1 637.2,42.8 637.2,55.5 637.2,70.2 628.8,76.9 610.2,76.9L546.3,76.9 559.6,59.5 610.8,59.5C615,59.5 616.9,58.2 616.9,55.2 616.9,52.1 614.9,50.8 610.6,50.8L574.4,50.8C558.1,50.8 548.7,43.4 548.7,30.7 548.7,16.9 558,10 576.9,10z"/></svg>
<div class="derecha"><div class="modos"><span>Modo</span><button id="mGuante" class="on" onclick="modo('guante')">GUANTE</button><button id="mCamara" onclick="modo('camara')">CÁMARA</button></div><span id="con" class="pill">conectando…</span></div></header>
<main>
<div class="card" id="guia">
<div class="gtop"><h2>Calibración</h2><span id="gPaso"></span></div>
<div class="pasos" id="gPasos"></div>
<div id="gTitulo"></div><div id="gDetalle"></div>
<div class="gcuenta" id="gCuenta"><div id="gSeg"></div><div class="bar"><i id="gBar"></i></div></div>
<div id="gSig"></div>
<div id="gBotones"><button class="si" onclick="cmd('s')">Sí, calibrar</button><button onclick="cmd('n')">No</button></div>
</div>

<div class="col">
<div class="card"><h2>Botones</h2>
<div class="btns">
<button id="bParada" onclick="boton('parada')">PARADA<small id="bParadaT">de emergencia</small></button>
<button id="bHome" onclick="boton('home')">HOME<small id="bHomeT">ir a HOME</small></button>
<button id="bCal" onclick="boton('cal')">CAL<small id="bCalT">calibrar la mano</small></button>
</div>
<div class="help" id="paradaInfo"></div></div>

<div class="grid">
<div class="card soloGuante"><h2>Batería del guante</h2><div class="big" id="bat">–</div><div class="bar"><i id="batBar"></i></div>
<span id="batEst" class="pill">–</span><div id="carga" class="sub"></div></div>
<div class="card"><h2>Mano</h2><div class="big" id="mano">–</div><div id="modo" style="font-size:14px;margin-top:4px"></div></div>
</div>

<div class="grid">
<div class="card"><h2>Tensión de los servos</h2><div class="big" id="tens">–</div><div class="bar"><i id="tensBar"></i></div>
<span id="tensEst" class="pill">–</span>
<div class="sub">Aviso &lt; 4.6 V · HOME &lt; 4.3 V · servos apagados &lt; 3.9 V</div></div>
<div class="card soloGuante"><h2>Comunicación con la mano</h2>
<div class="row"><span>Envíos con ACK</span><span id="ack"></span></div>
<div class="row"><span>Perdidos en la mano</span><span id="perd"></span></div>
<div class="row"><span>Última respuesta</span><span id="hace"></span></div>
<div class="row"><span>Envío</span><span id="envio"></span></div>
<div class="row"><span>Paquetes enviados</span><span id="seq"></span></div></div>
</div>

<div class="card soloGuante"><h2>Estado del guante</h2>
<div class="row"><span>Parada de emergencia</span><span id="parada"></span></div>
<div class="row"><span>HOME</span><span id="home"></span></div>
<div class="row"><span>Lectura de sensores</span><span id="lect"></span></div>
<div class="row"><span>Salto de batería (detección de carga)</span><span id="salto"></span></div>
<div class="row"><span>Encendido hace</span><span id="up"></span></div>
</div>
</div>

<div class="col">
<div class="card soloGuante"><h2>Sensores</h2><div class="sens" id="sens"></div></div>
<div class="card"><h2>Consola</h2><div id="log"></div>
<form onsubmit="enviar();return false"><input id="c" placeholder="Comando para el guante (ej: b)" autocomplete="off" maxlength="31"><button>Enviar</button></form></div>
</div>
</main>
<script>
// Carga aproximada: curva de descarga tipica de una LiPo de 1 celda (V en reposo -> %),
// reescalada para que 3.95 V sea el 100 % (por encima de 3.95 V muestra 100 %)
const CURVA=[[3.27,0],[3.61,7],[3.69,14],[3.71,21],[3.73,29],[3.75,36],[3.77,43],[3.79,50],[3.80,57],[3.82,64],[3.84,71],[3.85,79],[3.87,86],[3.91,93],[3.95,100]];
function porcBat(v){if(v<=CURVA[0][0])return 0;
 for(let i=1;i<CURVA.length;i++){const a=CURVA[i-1],b=CURVA[i];if(v<=b[0])return a[1]+(v-a[0])/(b[0]-a[0])*(b[1]-a[1]);}
 return 100;}

const $=id=>document.getElementById(id);let desde=0,fallos=0,calibrando=false;
const NF=["F1","F2","F3","F4","F5","F6","F7","F8"],NP=["Bpul","Bind","Bmed","Banu","Bmen","Apul","Aind","Amed","Aanu","Amen"];
const MODO=[["Siguiendo al guante","ok"],["PARADA: quieta donde está","er"],["Calibrando","av"],
 ["En HOME por tensión baja (rearmar con HOME)","er"],["En HOME por la batería del guante","er"],
 ["En HOME esperando el cero (HOME → HOME)","av"],["En HOME (botón HOME)","av"],["En HOME (comando h)","av"],["En HOME","av"],["Modo cámara: siguiendo a la cámara","ok"],
 ["Modo cámara: en HOME esperando a la PC","av"],["Modo cámara: servos sueltos (H en la PC)","er"]];
const TENS=[["sin medir (fuente apagada)","av"],["OK","ok"],["baja: los servos pierden fuerza","av"],
 ["crítica: mano en HOME","er"],["corte: servos apagados","er"]];
// Indicaciones de la calibracion (CAL_IND_... en paquete.h)
const IND=[null,
 ["Mano abierta y quieta","Dedos estirados y juntos, muñeca derecha. No te muevas."],
 ["Cerrá la mano fuerte","Doblá bien los nudillos y mantené el puño cerrado."],
 ["Cerrá la mano y mové la muñeca","Primero cerrá fuerte doblando los nudillos. Después llevá la muñeca adelante, al meñique y al pulgar."],
 ["Abrí y separá los dedos","Separalos hacia los costados, al máximo, y mantené."],
 ["Muñeca derecha y quieta","Mano abierta y la muñeca recta, sin moverla."],
 ["Muñeca hacia adelante","Doblala hacia adelante al máximo y mantené."],
 ["Volvé la muñeca al centro","Mano abierta, muñeca derecha y quieta."],
 ["Muñeca hacia el meñique","Llevala al costado del meñique, al máximo, y mantené."],
 ["Muñeca hacia el pulgar","Llevala al costado del pulgar, al máximo, y mantené."]];
// Orden de los pasos: boton CAL (10), c (3), m (7), ma (3, solo adelante)
const SEC={completa:[1,2,4,5,6,7,8,7,9,7],c:[1,3,4],m:[5,6,7,8,7,9,7],ma:[5,6,7]};
// Mano con el programa anterior a la pagina web: solo se sabe el patron del LED
const PATRON=[null,["Mano abierta y quieta","Muñeca derecha. No te muevas."],
 ["Hacé el movimiento que sigue","Cerrá la mano o llevá la muñeca a la postura que corresponde."],["Abrí y separá los dedos","Separalos al máximo y mantené."]];
let gFin=0,gDur=0,gFinal=0,gFinalOk=true,vioMano=false;
function cmd(c){return fetch('/cmd?c='+encodeURIComponent(c),{cache:'no-store'})}
function boton(b){if(b=='cal'&&camara)return;fetch('/boton?b='+b,{cache:'no-store'})}
// Modo guante / camara: la interfaz cambia enseguida; el guante lo confirma en /estado
let camara=false,tModo=0;
function verModo(c){camara=c;$('mGuante').className=c?'':'on';$('mCamara').className=c?'on':'';
 document.querySelectorAll('.soloGuante').forEach(e=>e.classList.toggle('off',c))}
function modo(m){tModo=Date.now();verModo(m=='camara');fetch('/boton?b='+m,{cache:'no-store'})}
function enviar(){const c=$('c').value.trim();if(c){cmd(c);$('c').value=''}}
function sn(v,t,cl){return '<span class="'+(v?cl:'ok')+'">'+(v?t:'no')+'</span>'}
function secuencia(d){if(d.calPasos==10)return SEC.completa;if(d.calPasos==7)return SEC.m;if(d.calPasos==3)return d.calInd>=5?SEC.ma:SEC.c;return null}
function guia(d){
 const g=$('guia'),ahora=performance.now();
 const enCurso=d.calPaso>0||d.manoCal||d.calLed==1||d.calLed==2;
 if(d.calPaso>0||d.manoCal||d.calLed==2)vioMano=true;   // la mano empezo a calibrar de verdad
 // Al terminar: "terminada" si la mano calibro; si nunca empezo, aviso (mano apagada o lejos)
 if(d.calLed==3||(calibrando&&!enCurso&&!d.calPregunta)){gFinal=ahora+6000;gFinalOk=vioMano||d.calLed==3;vioMano=false}
 calibrando=enCurso;
 let modo=d.calPregunta?'pregunta':enCurso?'calibrando':ahora<gFinal?'terminada':'';
 if(!modo){g.style.display='none';return}
 const nuevo=g.style.display!='block';g.style.display='block';if(nuevo)window.scrollTo({top:0,behavior:'smooth'});
 $('gBotones').style.display=modo=='pregunta'?'flex':'none';
 $('gCuenta').style.display='none';$('gSig').textContent='';$('gPasos').innerHTML='';$('gPaso').textContent='';gFin=0;
 if(modo=='pregunta'){$('gTitulo').textContent='¿Calibrar la mano?';
  $('gDetalle').textContent='Ponete el guante y dejá la mano a la vista. La calibración completa dura ~61 s: primero los dedos y después la muñeca. Se cancela sola en '+d.calSeg+' s.';return}
 if(modo=='terminada'){$('gTitulo').textContent=gFinalOk?'Calibración terminada ✓':'La mano no empezó a calibrar';
  $('gDetalle').textContent=gFinalOk?'La mano guardó la calibración. Ya podés usarla.':'Revisá que la mano esté prendida y conectada (Comunicación con la mano) y volvé a apretar CAL.';return}
 if(d.calPaso>0){
  const ind=IND[d.calInd]||['Seguí las indicaciones',''];$('gTitulo').textContent=ind[0];$('gDetalle').textContent=ind[1];
  $('gPaso').textContent='Paso '+d.calPaso+' de '+d.calPasos+(d.calPaso<=3&&d.calInd<5?' · dedos':' · muñeca');
  let h='';for(let k=1;k<=d.calPasos;k++)h+='<i class="'+(k<d.calPaso?'hecho':k==d.calPaso?'ahora':'')+'"></i>';$('gPasos').innerHTML=h;
  const s=secuencia(d),sig=s&&s[d.calPaso]?IND[s[d.calPaso]]:null;$('gSig').textContent=sig?'Después: '+sig[0]:'Último paso';
  if(d.calRest==65535){$('gDetalle').textContent=ind[1]+' Cuando estés en la postura, mandá n desde el monitor de la mano.'}
  else{gDur=d.calDur*100;gFin=ahora+d.calRest*100;$('gCuenta').style.display='flex'}
 }else if(d.manoCal){const p=PATRON[d.patron]||PATRON[1];$('gTitulo').textContent=p[0];$('gDetalle').textContent=p[1]}
 else{$('gTitulo').textContent='Iniciando la calibración…';$('gDetalle').textContent='Esperando que la mano empiece.'}
 cuenta()}
function cuenta(){if(!gFin)return;const r=Math.max(0,gFin-performance.now());
 $('gSeg').textContent=Math.ceil(r/1000)+' s';$('gBar').style.width=(gDur?Math.min(100,100*r/gDur):0)+'%'}
setInterval(cuenta,100);
function pinta(d){
 guia(d);
 if(!d.batMedible){$('bat').textContent='–';$('batEst').textContent='no se puede medir';$('batEst').className='pill er';$('batBar').style.width='0'}
 else{const p=Math.round(porcBat(d.bat)/5)*5;   // de a 5 %: la curva es muy empinada en el medio
  $('bat').innerHTML=d.bat.toFixed(2)+' V<span class="pct">'+Math.round(p)+' %</span>';
  const e=d.batBaja?['BLOQUEADA: cargar','er']:d.bat<d.batAviso?['queda poca carga','av']:['OK','ok'];
  $('batBar').style.width=p+'%';$('batBar').style.background='var(--'+e[1]+')';
  $('batEst').textContent=e[0];$('batEst').className='pill '+e[1]}
 $('carga').textContent=['No está cargando','Cargando','Llena (cargador enchufado)'][d.carga]+(d.batBaja?' · se desbloquea a '+d.batDesbloqueo.toFixed(2)+' V':'');
 $('bParada').className=d.parada?'on':'';$('bParadaT').textContent=d.parada?'tocar para liberar':'de emergencia';
 $('bHome').className=d.home?'on':'';$('bHomeT').textContent=d.home?'seguir al guante':'ir a HOME';
 const enCal=d.calPregunta||d.calLed==1||d.calLed==2||d.calPaso>0||d.manoCal;
 if(d.camara!==undefined&&!!d.camara!=camara&&Date.now()-tModo>1500)verModo(!!d.camara);
 $('bCal').className=camara?'dis':enCal?'on':'';$('bCalT').textContent=camara?'no se usa en modo cámara':enCal?'calibrando':'calibrar la mano';
 $('paradaInfo').innerHTML=d.parada?'<span class="er">PARADA ACTIVA · se libera con PARADA, desde la página o desde el guante</span>':'';
 $('mano').innerHTML=d.mano?'<span class="ok">Conectada</span>':'<span class="er">Sin respuesta</span>';
 const m=d.mano&&d.info?MODO[d.modo]||['?','av']:null;
 $('modo').innerHTML=m?'<span class="'+m[1]+'">'+m[0]+'</span>':d.mano?'<span class="sub">sin datos de estado (la mano tiene un programa viejo)</span>':'';
 if(d.info){const t=TENS[d.tensEst]||['?','av'];$('tens').textContent=d.tension.toFixed(2)+' V';
  $('tensBar').style.width=Math.max(0,Math.min(100,(d.tension-3.5)/(6.0-3.5)*100))+'%';$('tensBar').style.background='var(--'+t[1]+')';
  $('tensEst').textContent=t[0];$('tensEst').className='pill '+t[1]}
 else{$('tens').textContent='–';$('tensBar').style.width='0';$('tensEst').textContent=d.mano?'sin dato (la mano tiene un programa viejo)':'sin dato (la mano no responde)';$('tensEst').className='pill'}
 $('ack').innerHTML='<span class="'+(d.ack>=95?'ok':d.ack>=80?'av':'er')+'">'+d.ack.toFixed(1)+' %</span>';
 if(d.info){const tot=d.recib+d.perd,pp=tot?100*d.perd/tot:0;$('perd').innerHTML='<span class="'+(pp<=2?'ok':pp<=10?'av':'er')+'">'+d.perd+' de '+tot+' ('+pp.toFixed(1)+' %)</span>'}
 else $('perd').textContent='–';
 $('hace').innerHTML=d.hace<0?'<span class="er">nunca</span>':'<span class="'+(d.mano?'ok':'er')+'">hace '+(d.hace<1000?d.hace+' ms':(d.hace/1000).toFixed(d.hace<60000?1:0)+' s')+'</span>';
 $('envio').innerHTML=d.lento?'<span class="av">lento: 1 de cada 10 (la mano no responde)</span>':'<span class="ok">cada '+d.periodo+' ms</span>';
 $('seq').textContent=d.seq;
 $('parada').innerHTML=sn(d.parada,'ACTIVA','er');$('home').innerHTML=sn(d.home,'en HOME','av');
 $('lect').innerHTML='<span class="'+(d.lectura<=d.periodo-4?'ok':'av')+'">'+d.lectura+' ms de '+d.periodo+'</span>';
 $('salto').textContent=(d.salto>=0?'+':'')+d.salto.toFixed(3)+' V';
 $('up').textContent=Math.floor(d.t/60)+' min '+d.t%60+' s';
 let h='';d.r.forEach((v,i)=>h+='<div><b>'+NF[i]+'</b>'+(v>=9999999?'abierto':(v/1000).toFixed(1)+' k')+'</div>');
 d.pot.forEach((v,i)=>h+='<div><b>'+NP[i]+'</b>'+v+'</div>');$('sens').innerHTML=h;
 if(d.lineas.length){const l=$('log'),abajo=l.scrollTop+l.clientHeight>=l.scrollHeight-20;
  d.lineas.forEach(t=>{const x=document.createElement('div');x.textContent=t;
   if(/ERROR|BAJA|PARADA DE EMERGENCIA|no responde|se perdio|PROTECCION DESACTIVADA|TENSION (CRITICA|DE CORTE)|SIN SENAL/.test(t))x.className='er';
   else if(t.startsWith('MANO:'))x.className='mn';l.appendChild(x)});
  while(l.childNodes.length>300)l.removeChild(l.firstChild);if(abajo)l.scrollTop=l.scrollHeight}
 desde=d.hasta}
function pedir(){const ctl=new AbortController(),to=setTimeout(()=>ctl.abort(),1500);
 return fetch('/estado?desde='+desde,{signal:ctl.signal,cache:'no-store'}).then(r=>r.json())
 .then(d=>{fallos=0;$('con').textContent='conectado';$('con').className='pill ok';pinta(d)})
 .catch(()=>{if(++fallos>=2){$('con').textContent='sin conexión';$('con').className='pill er'}})
 .finally(()=>clearTimeout(to))}
function ciclo(){pedir().finally(()=>setTimeout(ciclo,calibrando?250:500))}
ciclo();
</script></body></html>
)rawliteral";
