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
*{box-sizing:border-box}
body{
 margin:0;
 background:#0a0d0c;
 color:#edf3ef;
 font:15px system-ui,sans-serif
}
main{
 max-width:1050px;
 margin:auto;
 padding:24px
}
header{
 display:flex;
 justify-content:space-between;
 align-items:center;
 border-bottom:1px solid #29332e;
 padding-bottom:20px
}
h1{
 color:#55e69b;
 letter-spacing:4px;
 font-size:20px
}
h2{font-size:17px}
small,label{color:#93a49b}
section{
 background:#111614;
 border:1px solid #29332e;
 padding:18px;
 margin-top:18px;
 border-radius:6px
}
.grid{
 display:grid;
 grid-template-columns:repeat(auto-fit,minmax(140px,1fr));
 gap:12px
}
strong{
 display:block;
 font-size:26px;
 color:#55e69b;
 margin-top:8px
}
input,button,select,textarea{
 background:#18201c;
 color:#edf3ef;
 border:1px solid #34453c;
 padding:10px;
 border-radius:4px;
 max-width:100%
}
button{
 cursor:pointer;
 background:#55e69b;
 color:#08130d;
 font-weight:600
}
textarea{
 width:100%;
 min-height:200px;
 resize:vertical
}
canvas{
 width:100%;
 background:#0a0d0c;
 margin-top:15px
}
a{color:#55e69b}
#message{color:#ffaf52}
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

<select id="profiles" onchange="openProfile()"></select>

<button onclick="duplicate()">New copy</button>

<p>
<small>
Editable JSON. Factory profiles are read-only.
</small>
</p>

<textarea id="editor"></textarea>

<p>
<button onclick="saveProfile()">Save profile</button>
<button onclick="removeProfile()">Delete</button>
</p>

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
 const response=await fetch(path,options);

 if(!response.ok){
  throw new Error(await response.text());
 }

 return response.json();
}

async function status(){
 try{
  const d=await api('/api/status');

  $('connection').textContent='Connected';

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
  $('connection').textContent='Disconnected';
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

status();

setInterval(status,1000);

loadProfiles().catch(console.error);
loadLogs().catch(console.error);
</script>

</body>
</html>
)LYRION";