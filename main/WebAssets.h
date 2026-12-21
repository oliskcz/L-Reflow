#pragma once

#include <Arduino.h>

const char WEB_INDEX[] PROGMEM = R"LYRION(
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>Lyrion</title>

<style>
:root{
 --bg:#0b0e0d;--panel:#121715;--surface:#1a211e;--border:#26302b;
 --green:#55e69b;--white:#eef3f0;--muted:#94a59c;--warn:#ffaf52
}
*{box-sizing:border-box}
body{
 margin:0;background:var(--bg);color:var(--white);
 font:14px/1.5 Inter,-apple-system,"Segoe UI",system-ui,sans-serif;
 font-weight:400
}
main{max-width:1080px;margin:auto;padding:24px 16px 48px}
header{
 display:flex;justify-content:space-between;align-items:center;
 padding-bottom:18px;margin-bottom:18px;border-bottom:1px solid var(--border)
}
h1{color:var(--green);letter-spacing:5px;font-size:18px;font-weight:500;margin:0}
h2{font-size:15px;font-weight:500;margin:0 0 14px}
small,label{color:var(--muted);font-size:11px;letter-spacing:1px;font-weight:400}
section{
 background:var(--panel);border:1px solid var(--border);
 padding:18px;margin-top:14px;border-radius:12px
}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(170px,1fr));gap:12px}
.grid section{margin:0}
strong{display:block;font-size:26px;font-weight:400;color:var(--green);margin-top:8px}
#connection{
 font-size:12px;color:var(--muted);padding:6px 12px;
 border:1px solid var(--border);border-radius:999px;background:var(--panel)
}
#connection.on{color:var(--green)}
#connection.off{color:#ff6b6b}
input,button,select,textarea{
 background:var(--surface);color:var(--white);
 border:1px solid var(--border);padding:10px 14px;
 border-radius:8px;max-width:100%;font:inherit
}
select{min-width:200px}
button{cursor:pointer;background:var(--green);color:#07160e;border-color:transparent;font-weight:500}
button.alt{background:var(--surface);color:var(--white);border-color:var(--border)}
textarea{
 width:100%;min-height:220px;resize:vertical;margin-top:10px;
 font:12px/1.5 ui-monospace,Consolas,monospace
}
canvas{width:100%;height:auto;background:#0c110e;border:1px solid var(--border);border-radius:8px}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
p{margin:10px 0 0}
a{color:var(--green);text-decoration:none}
#logs a{display:block;padding:8px 0;border-bottom:1px solid var(--border)}
#message{color:var(--warn)}
@media(max-width:600px){
 main{padding:16px 12px 40px}
 .grid{grid-template-columns:1fr 1fr;gap:10px}
 strong{font-size:21px}
 section{padding:14px}
 .row button,.row select{flex:1 1 auto}
}
</style>
</head>

<body>
<main>

<header>
<h1>LYRION</h1>
<span id="connection">Connecting...</span>
</header>

<div class="grid">

<section>
<small>PLATE TEMPERATURE</small>
<strong id="temp">--</strong>
</section>

<section>
<small>ESTIMATED SETPOINT</small>
<strong id="set">--</strong>
</section>

<section>
<small>FAN OUTPUT</small>
<strong id="fan">--</strong>
</section>

<section>
<small>SESSION</small>
<strong id="state">--</strong>
</section>

</div>

<section>
<h2>Live temperature</h2>
<canvas width="900" height="240" id="graph"></canvas>
</section>

<section>
<h2>Profiles</h2>

<div class="row">
<select id="profiles" onchange="openProfile()"></select>
<button class="alt" onclick="duplicate()">New copy</button>
</div>

<p>
<small>
Editable JSON. Factory profiles are read-only.
</small>
</p>

<textarea id="editor"></textarea>

<div class="row" style="margin-top:12px">
<button onclick="saveProfile()">Save profile</button>
<button class="alt" onclick="removeProfile()">Delete</button>
</div>

<div id="message"></div>
</section>

<section>
<h2>Recorded sessions</h2>
<div id="logs"></div>
</section>

<section>
<small>
Physical heating cannot be started from this page.
</small>
</section>

</main>

<script>
const $=id=>document.getElementById(id);

let profiles=[];
let history=[];
let editId=-1;

async function api(path,options={}){
 const response=await fetch(path,{cache:'no-store',credentials:'same-origin',...options});

 if(!response.ok){
  throw new Error(await response.text());
 }

 return response.json();
}

async function status(){
 try{
  const d=await api('/api/status');

  $('connection').textContent='Connected';$('connection').className='on';

  $('temp').textContent=
   d.temperature===null?'Sensor fault':
   d.temperature.toFixed(1)+' °C';

  $('set').textContent=d.setpoint+' °C';
  $('fan').textContent=d.fan1+'%';
  $('state').textContent=d.state;

  if(Number.isFinite(d.temperature)){
   history.push(d.temperature);
   if(history.length>300)history.shift();
   draw();
  }

 }catch(e){
  $('connection').textContent='Disconnected';$('connection').className='off';
 }
}

function draw(){
 const c=$('graph');
 const g=c.getContext('2d');

 g.clearRect(0,0,c.width,c.height);

 const top=Math.max(100,Math.ceil(Math.max(...history)/50)*50+50);

 for(let i=0;i<=4;i++){
  let y=15+i*50;

  g.strokeStyle='#29332e';
  g.beginPath();
  g.moveTo(40,y);
  g.lineTo(890,y);
  g.stroke();

  g.fillStyle='#93a49b';
  g.font='11px sans-serif';
  g.fillText((top*(4-i)/4).toFixed(0),4,y+4);
 }

 g.beginPath();
 g.lineWidth=2;
 g.strokeStyle='#55e69b';

 history.forEach((v,i)=>{
  let x=40+i*850/299;
  let y=215-v/top*200;

  if(i===0)g.moveTo(x,y);
  else g.lineTo(x,y);
 });

 g.stroke();
}

async function loadProfiles(){
 profiles=await api('/api/profiles');

 $('profiles').replaceChildren();

 profiles.forEach((p,i)=>{
  const option=document.createElement('option');
  option.value=i;
  option.textContent=p.name+(p.factory?' [factory]':'');
  $('profiles').append(option);
 });

 openProfile();
}

function openProfile(){
 editId=Number($('profiles').value);

 const p=profiles[editId];

 if(!p)return;

 $('editor').value=JSON.stringify(p,null,2);
}

function duplicate(){
 const p=JSON.parse($('editor').value);

 p.name=p.name.substring(0,22)+' copy';

 delete p.factory;
 delete p.id;

 editId=-1;

 $('editor').value=JSON.stringify(p,null,2);
}

async function saveProfile(){
 try{
  const p=JSON.parse($('editor').value);
  p.id=editId;

  await api('/api/profiles',{
   method:'POST',
   headers:{'Content-Type':'application/json'},
   body:JSON.stringify(p)
  });

  $('message').textContent='Profile saved to device.';
  await loadProfiles();

 }catch(e){
  $('message').textContent=e.message;
 }
}

async function removeProfile(){
 if(editId<0)return;

 if(!confirm('Delete this custom profile?'))return;

 try{
  await api('/api/profiles?id='+editId,{
   method:'DELETE'
  });

  await loadProfiles();

 }catch(e){
  $('message').textContent=e.message;
 }
}

async function loadLogs(){
 const logs=await api('/api/logs');

 $('logs').replaceChildren();

 logs.forEach(id=>{
  const a=document.createElement('a');
  a.href='/api/log?id='+id;
  a.textContent='Session #'+id+' — Download CSV';

  $('logs').append(a,document.createElement('br'));
 });

 if(!logs.length){
  $('logs').textContent='No recorded sessions.';
 }
}

(async function loop(){await status();setTimeout(loop,1000);})();

loadProfiles().catch(console.error);
loadLogs().catch(console.error);
</script>

</body>
</html>
)LYRION";