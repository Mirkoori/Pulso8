// [id, sezione, nome, min, max, default, scala, unita]
const K=[
 [0,'osc','VCO 1 freq',10,10000,55,'log','Hz'],[2,'osc','VCO 1 onda',0,1,0,['TRI','QUADRA']],
 [1,'osc','VCO 2 freq',10,10000,82,'log','Hz'],[3,'osc','VCO 2 onda',0,1,0,['TRI','QUADRA']],
 [4,'osc','EG > VCO 1',-1,1,.3,'lin','%'],[5,'osc','EG > VCO 2',-1,1,0,'lin','%'],
 [6,'osc','VCO decay',.01,10,.08,'log','s'],[7,'osc','Hard sync',0,1,0,['OFF','ON']],
 [8,'osc','FM 1 > 2',0,1,0,'lin','%'],[9,'osc','Seq pitch',0,2,0,['VCO 1+2','OFF','VCO 2']],
 [10,'mix','VCO 1',0,1,.8,'lin','%'],[11,'mix','VCO 2',0,1,0,'lin','%'],[12,'mix','Noise',0,1,0,'lin','%'],
 [13,'vcf','Cutoff',20,20000,800,'log','Hz'],[14,'vcf','Resonance',0,1,.2,'lin','%'],[15,'vcf','Modo',0,1,0,['PASSA BASSO','PASSA ALTO']],
 [16,'vcf','VCF decay',.01,10,.25,'log','s'],[17,'vcf','EG > cutoff',-1,1,.3,'lin','%'],[18,'vcf','Noise > VCF',0,1,0,'lin','%'],
 [19,'vca','VCA decay',.01,10,.4,'log','s'],[20,'vca','Attacco',0,1,0,['FAST','SLOW']],
 [22,'vca','Tempo',.7,700,8,'log','Hz'],[21,'vca','Volume',0,1,.6,'lin','%']];
const P={'Kick':{},
 'Tom':{0:110,4:.2,6:.15,19:.5,13:1500},
 'Rullante':{0:190,10:.4,12:.9,13:3000,19:.2,16:.12,4:.15},
 'Hi-hat':{10:0,12:1,15:1,13:7000,14:.35,19:.07,16:.05,17:0,22:14},
 'Basso':{0:55,1:55.4,2:1,10:.7,11:.6,4:0,13:220,14:.55,16:.2,17:.5,19:.3},
 'Campana FM':{0:523,1:311,8:.45,11:.9,10:0,4:0,13:12000,17:0,19:1.6},
 'Zap sync':{1:220,7:1,10:0,11:.9,5:.6,6:.3,13:5000,19:.35},
 'Patch: melodia nel filtro':{9:1,10:.45,14:.92,13:600,17:0,18:.85,19:.3},
 'Patch: decay dinamico':{0:90,13:2500,19:.25},
 'Patch: tempo elastico':{0:70,6:.3,4:.25,19:.15},
 'Patch: feedback':{0:45,12:.6,13:900,14:.6,19:.5}};
// patch ricavate da idee pubblicate online (Voltpages, manuale DFAM, Patch Library)
Object.assign(P,{
 'Web: filtro percussivo':{9:1,10:0,11:0,12:0,13:320,14:.85,17:.6,16:.04,18:1,19:.25},
 'Web: FM Toys':{0:220,1:330,3:1,8:.7,9:2,10:.6,11:.6,13:6000,18:.5,19:.3},
 'Web: hi-hat variabili':{9:1,10:0,11:0,12:1,13:5000,14:.3,15:1,19:.32,16:.06,17:0},
 'Web: talking drum':{0:110,1:165,9:2,10:.6,11:0,13:630,14:.2,18:1,19:.3},
 'Web: ritmo che cambia':{0:80,1:13,4:.3,9:0,10:.8,13:1800,19:.3}});
// ingresso: uscita
const PP={'Patch: melodia nel filtro':{8:8},'Patch: decay dinamico':{3:7,5:7},'Patch: tempo elastico':{12:3},'Patch: feedback':{4:0},
 'Web: filtro percussivo':{8:8},'Web: FM Toys':{8:5},'Web: hi-hat variabili':{3:8},'Web: talking drum':{8:5},'Web: ritmo che cambia':{2:5}};
const PSTEPS={'Patch: melodia nel filtro':[0,.25,.58,.25,1,.58,-.17,.83],
 'Web: filtro percussivo':[0,.58,1,-.42,.25,1.25,-.17,.75],
 'Web: FM Toys':[0,.58,-.42,1,.25,-.17,.75,1.25],
 'Web: hi-hat variabili':[-3,-1.5,-2.5,-.5,-3,-2,-1,0],
 'Web: talking drum':[0,1.5,.5,2.25,-.5,1,2,.25],
 'Web: ritmo che cambia':[0,0,.58,0,-.42,0,.25,1]};
const $=id=>document.getElementById(id), KEY='pulso8';
const def=()=>({p:Object.fromEntries(K.map(k=>[k[0],k[5]])),
  pitch:[0,0,0,0,0,0,0,0],vel:[1,.5,.7,.5,.9,.5,.7,.6],patch:{},scenes:emptyScenes()});
function emptyScenes(){return Array.from({length:8},()=>({used:false,reps:1,v:null}))}
let S=def(); try{const s=JSON.parse(localStorage.getItem(KEY));if(s&&s.p)S={patch:{},scenes:emptyScenes(),...s}}catch{}
let node,ctx,an,running=false,starting;
// dentro il plugin JUCE il motore e' in C++: i messaggi vanno al processore
const PLUGIN=!!window.__JUCE__?.backend;
const send=(...m)=>PLUGIN?window.__JUCE__.backend.emitEvent('msg',{m}):node&&node.port.postMessage(m);
const persist=()=>{if(PLUGIN)return;try{localStorage.setItem(KEY,JSON.stringify(S))}catch{}};
const draws=[];

const pt=a=>[30+27*Math.sin(a*Math.PI/180),30-27*Math.cos(a*Math.PI/180)].map(n=>n.toFixed(2)).join(' ');
const arc=(a,b)=>`M${pt(a)}A27 27 0 ${b-a>180?1:0} 1 ${pt(b)}`;
document.body.insertAdjacentHTML('beforeend','<svg width="0" height="0" style="position:absolute"><radialGradient id="cap" cx="38%" cy="30%" r="80%"><stop offset="0" stop-color="#585d78"/><stop offset=".55" stop-color="#2b2e42"/><stop offset="1" stop-color="#161826"/></radialGradient></svg>');
function knob(parent,label,min,max,dflt,scale,unit,get,set){
  const el=document.createElement('div');el.className='k';
  el.innerHTML=`<div class="dial" tabindex="0" role="slider" aria-label="${label}"><svg viewBox="0 0 60 60"><path class="track"/><path class="val"/><circle cx="30" cy="30" r="20" fill="url(#cap)" stroke="#05060a" stroke-width="1.5"/><line class="ptr" x1="30" y1="23" x2="30" y2="13"/></svg></div><span>${label}</span><output></output>`;
  parent.appendChild(el);
  const d=el.firstChild,log=scale==='log';
  const toN=v=>log?Math.log(v/min)/Math.log(max/min):(v-min)/(max-min);
  const fromN=n=>log?min*Math.pow(max/min,n):min+n*(max-min);
  const [track,val,,ptr]=d.firstChild.children;track.setAttribute('d',arc(-135,135));
  const zero=!log&&min<0?0:-135;
  const show=()=>{const v=get(),an=-135+270*toN(v);ptr.setAttribute('transform',`rotate(${an} 30 30)`);
    val.setAttribute('d',Math.abs(an-zero)<1?'':arc(Math.min(an,zero),Math.max(an,zero)));
    let t;if(unit==='Hz')t=v>=1000?(v/1000).toFixed(2)+' kHz':v.toFixed(v<20?1:0)+' Hz';
    else if(unit==='s')t=v<1?Math.round(v*1000)+' ms':v.toFixed(1)+' s';
    else if(unit==='oct')t=(v>0?'+':'')+(v*12).toFixed(1)+' st';
    else t=Math.round(v*100)+'%';
    el.lastChild.textContent=t;d.setAttribute('aria-valuetext',t)};
  const put=n=>{set(fromN(Math.min(1,Math.max(0,n))));show();persist()};
  let y;const gest=on=>{if(PLUGIN)send('gesture',el.dataset.m,on)};d.onpointerup=d.onpointercancel=()=>gest(0);
  d.onpointerdown=e=>{gest(1);y=e.clientY;d.setPointerCapture(e.pointerId);d.focus()};
  d.onpointermove=e=>{if(!d.hasPointerCapture(e.pointerId))return;put(toN(get())+(y-e.clientY)/(e.shiftKey?1200:200));y=e.clientY};
  d.ondblclick=()=>put(toN(dflt));
  d.addEventListener('wheel',e=>{e.preventDefault();put(toN(get())-Math.sign(e.deltaY)*(e.shiftKey?.003:.025))},{passive:false});
  d.onkeydown=e=>{const s={ArrowUp:1,ArrowRight:1,ArrowDown:-1,ArrowLeft:-1}[e.key];if(s){e.preventDefault();put(toN(get())+s*(e.shiftKey?.002:.02))}};
  el.midi=v=>put(v/127);
  draws.push(show);show();
  return el;
}
for(const [id,sec,label,min,max,dflt,scale,unit] of K){
  const parent=$('s-'+sec);
  if(Array.isArray(scale)){
    const el=document.createElement('div');el.className='sw';el.innerHTML=`<span>${label}</span><div class="seg">${scale.map(n=>`<button>${n}</button>`).join('')}</div>`;parent.appendChild(el);
    const bs=[...el.querySelectorAll('button')],show=()=>bs.forEach((b,i)=>{b.classList.toggle('on',i===S.p[id]);b.setAttribute('aria-pressed',i===S.p[id])});
    el.dataset.m='s'+id;el.midi=(v,note)=>{const i=note?(S.p[id]+1)%bs.length:Math.min(bs.length-1,Math.floor(v*bs.length/128));if(i!==S.p[id])bs[i].onclick()};
    bs.forEach((b,i)=>b.onclick=()=>{S.p[id]=i;show();send('set',id,i);persist()});
    draws.push(show);show();
  }else knob(parent,label,min,max,dflt,scale,unit,()=>S.p[id],v=>{S.p[id]=v;send('set',id,v)}).dataset.m='p'+id;
}
const steps=[];
for(let i=0;i<8;i++){
  const c=document.createElement('div');c.className='step';
  c.innerHTML=`<div class="led" title="Vai a questo step">${i+1}</div>`;const lit=()=>c.style.setProperty('--v',S.vel[i]);draws.push(lit);lit();$('s-seq').appendChild(c);steps.push(c);
  const st=()=>send('setStep',i,S.pitch[i],S.vel[i]);
  knob(c,'Pitch',-5,5,0,'lin','oct',()=>S.pitch[i],v=>{S.pitch[i]=Math.round(v*12)/12;st()}).dataset.m='pitch'+i;
  knob(c,'Velocity',0,1,1,'lin','%',()=>S.vel[i],v=>{S.vel[i]=v;lit();st()}).dataset.m='vel'+i;
  c.firstChild.onclick=async()=>{await start();if(running)return;let n=(i-cur+8)%8;while(n--)send('advance');cur=i;mark(i)};
}
let cur=7;const mark=i=>steps.forEach((s,j)=>s.classList.toggle('now',i===j));
function pushAll(){for(const k of K)send('set',k[0],S.p[k[0]]);for(let i=0;i<8;i++)send('setStep',i,S.pitch[i],S.vel[i]);for(let i=0;i<15;i++)send('patch',i,S.patch[i]??-1)}
function refresh(){draws.forEach(f=>f());pushAll();persist();drawCables()}

async function start(){
  if(PLUGIN)return;
  if(starting){await starting;return ctx.resume()}
  starting=(async()=>{
    ctx=new AudioContext({latencyHint:'interactive'});
    const src=$('worklet-src').textContent;
    try{await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([src],{type:'text/javascript'})))}
    catch{await ctx.audioWorklet.addModule('data:text/javascript,'+encodeURIComponent(src))}
    const wasm=Uint8Array.from(atob(WASM),c=>c.charCodeAt(0));
    node=new AudioWorkletNode(ctx,'pulso8',{numberOfInputs:1,outputChannelCount:[2],processorOptions:{wasm}});
    node.port.onmessage=e=>{cur=e.data&7;mark(cur);setRunUI(!!(e.data&8));onScene((e.data>>4)-1)};
    an=ctx.createAnalyser();an.fftSize=4096;node.connect(an);an.connect(ctx.destination);
    pushAll();pushScenes();scope();window.p8={ctx,an};
  })();
  await starting;return ctx.resume();
}
function scope(){
  const c=$('scope'),g=c.getContext('2d'),b=new Float32Array(an.fftSize),W=c.width,H=c.height;
  const gr=g.createLinearGradient(0,0,W,0);['#38e1ff','#b57bff','#ff5d8f','#ff9d42'].forEach((k,i)=>gr.addColorStop(i/3,k));
  (function f(){an.getFloatTimeDomainData(b);g.globalCompositeOperation='source-over';g.fillStyle='rgba(7,9,16,.38)';g.fillRect(0,0,W,H);
    g.fillStyle='#ffffff12';for(let x=0;x<W;x+=W/16)g.fillRect(x,0,2,H);g.fillRect(0,H/2,W,2);
    let s=0;for(let i=1;i<2000;i++)if(b[i-1]<0&&b[i]>=0){s=i;break}
    g.strokeStyle=gr;g.lineJoin='round';g.globalCompositeOperation='lighter';
    for(const [w,al] of [[12,.18],[3,1]]){g.lineWidth=w;g.globalAlpha=al;g.beginPath();
      for(let x=0;x<=W;x+=2){const v=b[s+Math.floor(x*1999/W)];g.lineTo(x,H/2-v*H*1.05)}g.stroke()}
    g.globalAlpha=1;requestAnimationFrame(f)})();
}
function setRunUI(r){if(r===running)return;running=r;$('trig').disabled=$('adv').disabled=r;$('run').classList.toggle('on',r);$('run').textContent=r?'■ Stop':'▶ Run'}
async function toggle(){await start();const r=!running;send('run',r?1:0);setRunUI(r)}
$('run').onclick=toggle;
$('trig').onclick=async()=>{await start();send('trigger')};
$('adv').onclick=async()=>{await start();send('advance')};
addEventListener('keydown',e=>{
  if(e.repeat||e.metaKey||e.ctrlKey||e.target.id==='pname')return;
  if(e.code==='Space'){e.preventDefault();toggle()}
  else if(e.key==='t')$('trig').click();else if(e.key==='a')$('adv').click();
});
// i bottoni non devono tenere il focus, altrimenti Spazio li riattiva
addEventListener('click',e=>e.target.closest('button')?.blur());
const sel=$('preset'),UKEY='pulso8-presets';
let mine={};if(!PLUGIN)try{mine=JSON.parse(localStorage.getItem(UKEY))||{}}catch{}
let myNames=Object.keys(mine).sort(),chosen='';
const esc=t=>t.replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
function listPresets(){
  sel.innerHTML='<option value="">Preset suono…</option>'+(myNames.length?`<optgroup label="Miei preset">${myNames.map(n=>`<option value="u:${esc(n)}">${esc(n)}</option>`).join('')}</optgroup>`:'')+
    [['Suoni',n=>!n.includes(':')],['Patchbay',n=>n.startsWith('Patch:')],['Patchbay dal web',n=>n.startsWith('Web:')]]
    .map(([g,f])=>`<optgroup label="${g}">${Object.keys(P).filter(f).map(n=>`<option value="${n}">${n.replace(/^(Web|Patch): /,'')}</option>`).join('')}</optgroup>`).join('');
  sel.value=chosen;if(sel.selectedIndex<0)sel.value=chosen='';
  $('pdel').hidden=!chosen.startsWith('u:');
}
sel.onchange=()=>{const n=sel.value;chosen=n;$('pdel').hidden=!n.startsWith('u:');sel.blur();if(!n)return;
  if(n.startsWith('u:'))return loadMine(n.slice(2));
  const d=def();
  for(const k of K)if(k[0]!==21&&k[0]!==22)S.p[k[0]]=d.p[k[0]];
  Object.assign(S.p,P[n]);S.patch={...PP[n]};if(PSTEPS[n])S.pitch=[...PSTEPS[n]];refresh()};
const saveMine=()=>{try{localStorage.setItem(UKEY,JSON.stringify(mine))}catch{}};
function loadMine(name){
  if(PLUGIN)return send('presetLoad',name);
  const m=mine[name];if(!m)return;const d=JSON.parse(JSON.stringify(m)),vol=S.p[21];
  setChain(false);curScene=-1;
  S={...S,p:{...d.p,21:vol},pitch:d.pitch,vel:d.vel,patch:d.patch,scenes:d.scenes||S.scenes};
  refresh();pushScenes();drawScenes();
}
$('psave').onclick=()=>{const f=$('pform');f.hidden=!f.hidden;if(f.hidden)return;
  let i=1;while(myNames.includes('Preset '+i))i++;
  $('pname').value=chosen.startsWith('u:')?chosen.slice(2):'Preset '+i;$('pname').focus();$('pname').select();fit();drawCables()};
function savePreset(){
  // stessi caratteri ammessi nei nomi di file
  const name=$('pname').value.replace(/["#@,;:<>*^|?\\\/]/g,'').trim();if(!name)return;
  if(PLUGIN)send('presetSave',name);
  else{const m={p:S.p,pitch:S.pitch,vel:S.vel,patch:S.patch};if(S.scenes.some(s=>s.used))m.scenes=S.scenes;
    mine[name]=JSON.parse(JSON.stringify(m));saveMine();myNames=Object.keys(mine).sort()}
  chosen='u:'+name;$('pform').hidden=true;$('pname').blur();listPresets();fit();drawCables();
}
$('pok').onclick=savePreset;
$('pname').onkeydown=e=>{if(e.key==='Enter')savePreset();else if(e.key==='Escape')$('pform').hidden=true};
$('pdel').onclick=()=>{const name=chosen.slice(2);
  if(PLUGIN){send('presetDelete',name);myNames=myNames.filter(n=>n!==name)}
  else{delete mine[name];saveMine();myNames=Object.keys(mine).sort()}
  chosen='';listPresets()};

// ---- scene ----
let armScene=null,chainOn=false,curScene=-1;
const slots=[];
for(let i=0;i<8;i++){
  const d=document.createElement('div');d.className='slot';
  d.innerHTML=`<button data-m="scene${i}">${i+1}</button><select aria-label="Ripetizioni scena ${i+1}">${[1,2,4,8,16].map(n=>`<option value="${n}">×${n}</option>`).join('')}</select>`;
  $('slots').appendChild(d);slots.push(d);
  d.firstChild.onclick=()=>pickScene(i);
  d.lastChild.onchange=e=>{S.scenes[i].reps=+e.target.value;send(...(PLUGIN?['sceneReps',i,S.scenes[i].reps]:['sceneMeta',i,S.scenes[i].used?1:0,S.scenes[i].reps]));persist();e.target.blur()};
}
function drawScenes(){
  slots.forEach((d,i)=>{const s=S.scenes[i];d.classList.toggle('used',s.used);d.classList.toggle('cur',i===curScene&&s.used);d.lastChild.value=s.reps});
  $('chain').classList.toggle('on',chainOn);$('chain').textContent=chainOn?'■ Ferma scene':'▶ Avvia scene';
  $('chain').disabled=!chainOn&&!S.scenes.some(s=>s.used);
}
const snap=()=>[...K.map((_,i)=>S.p[i]),...S.pitch,...S.vel,...Array.from({length:15},(_,i)=>S.patch[i]??-1)];
function pushScene(i){const s=S.scenes[i];if(s.v)s.v.forEach((v,k)=>send('sceneValue',i,k,v));send('sceneMeta',i,s.used?1:0,s.reps)}
function pushScenes(){if(PLUGIN)return;for(let i=0;i<8;i++)pushScene(i);send('chainOn',chainOn?1:0)}
// copia una scena nei controlli (volume e tempo restano)
function showScene(i){
  const v=S.scenes[i].v;K.forEach((_,k)=>{if(k!==21&&k!==22)S.p[k]=v[k]});
  S.pitch=v.slice(23,31);S.vel=v.slice(31,39);S.patch={};v.slice(39,54).forEach((o,k)=>{if(o>=0)S.patch[k]=o});
  draws.forEach(f=>f());persist();drawCables();
}
function onScene(i){if(i<0||!chainOn||i===curScene||!S.scenes[i].used)return;curScene=i;showScene(i);drawScenes()}
function arm2(m){armScene=armScene===m?null:m;$('scsave').classList.toggle('on',armScene==='save');$('scclear').classList.toggle('on',armScene==='clear');$('s-scn').classList.toggle('arm',!!armScene)}
function pickScene(i){
  const s=S.scenes[i];
  if(armScene==='save'){
    s.used=true;curScene=i;
    if(PLUGIN)send('sceneSave',i);else{s.v=snap();pushScene(i);persist()}
    arm2(null);
  }else if(armScene==='clear'){
    s.used=false;
    if(PLUGIN)send('sceneClear',i);else{pushScene(i);persist()}
    arm2(null);
  }else if(s.used){
    curScene=i;
    if(PLUGIN){chainOn=false;send('sceneLoad',i)}else{setChain(false);showScene(i);pushAll()}
  }
  drawScenes();
}
function setChain(on){chainOn=on;if(on)curScene=-1;send(...(PLUGIN?['chain',on?1:0]:['chainOn',on?1:0]));drawScenes()}
$('scsave').onclick=()=>arm2('save');
$('scclear').onclick=()=>arm2('clear');
$('chain').onclick=async()=>{await start();const on=!chainOn;setChain(on);if(on&&!running){send('run',1);setRunUI(true)}};
listPresets();drawScenes();
$('save').onclick=()=>{const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify(S,null,1)],{type:'application/json'}));a.download='pulso8-pattern.json';a.click()};
$('load').onclick=()=>$('file').click();
$('file').onchange=async e=>{try{const s=JSON.parse(await e.target.files[0].text());
  const d=def();setChain(false);curScene=-1;S={p:{...d.p,...s.p},pitch:s.pitch.slice(0,8),vel:s.vel.slice(0,8),patch:{...s.patch},scenes:s.scenes||emptyScenes()};refresh();pushScenes();drawScenes()}catch{alert('File non valido')}e.target.value=''};

// ---- patchbay ----
const INS=['Trigger','VCA CV','Velocity','VCA decay','Ext audio','VCF decay','Noise level','VCO decay','VCF mod','VCO 1 CV','1>2 FM amt','VCO 2 CV','Tempo','Run/Stop','Adv/Clock'];
const OUTS=['VCA','VCA EG','VCF EG','VCO EG','VCO 1','VCO 2','Trigger','Velocity','Pitch'];
const COL=['#38e1ff','#b57bff','#ff5d8f','#ff9d42','#7dffb2','#ffd84d','#ff6b5d','#6b8cff','#e8ecf4'];
// come sul pannello hardware: 3 colonne x 8 righe, numeri negativi = uscite (-1-n)
const LAYOUT=[0,1,-1, 2,3,-2, 4,5,-3, 6,7,-4, 8,9,-5, 10,11,-6, 12,13,-7, 14,-9,-8];
const jacks={};let drag=null,armed=null,ghost=null;
for(const c of LAYOUT){
  const out=c<0,n=out?-1-c:c,el=document.createElement('div');
  el.className='jack'+(out?' out':'');el.tabIndex=0;el.dataset.j=(out?'o':'i')+n;
  el.innerHTML=`<i></i>${out?OUTS[n]:INS[n]}`;$('s-pb').insertBefore(el,$('unplug'));jacks[el.dataset.j]=el;
  el.onpointerdown=e=>{e.preventDefault();drag={from:el.dataset.j,moved:false,x:e.clientX,y:e.clientY}};
  el.onkeydown=e=>{if(e.key==='Enter'){e.preventDefault();tap(el.dataset.j)}};
}
const main=document.querySelector('main');
function center(el){const i=el.firstChild;let x=i.offsetWidth/2,y=i.offsetHeight/2,n=i;while(n&&n!==main){x+=n.offsetLeft;y+=n.offsetTop;n=n.offsetParent}return[x,y]}
const curve=([x1,y1],[x2,y2])=>{const s=40+Math.hypot(x2-x1,y2-y1)*.25;return`M${x1} ${y1}C${x1-20} ${y1+s} ${x2-20} ${y2+s} ${x2} ${y2}`};
function drawCables(){
  const svg=$('cables');svg.setAttribute('width',main.offsetWidth);svg.setAttribute('height',main.offsetHeight);
  svg.innerHTML='';
  for(const [i,o] of Object.entries(S.patch)){
    const p=document.createElementNS('http://www.w3.org/2000/svg','path');
    p.setAttribute('d',curve(center(jacks['o'+o]),center(jacks['i'+i])));p.setAttribute('stroke',COL[o]);
    svg.appendChild(p);
  }
}
function unplug(i){delete S.patch[i];send('patch',+i,-1);persist();drawCables()}
function connect(a,b){
  if(a[0]===b[0])return false;
  const [i,o]=a[0]==='i'?[a.slice(1),b.slice(1)]:[b.slice(1),a.slice(1)];
  S.patch[i]=+o;send('patch',+i,+o);persist();drawCables();return true;
}
function arm(j){if(armed)jacks[armed].classList.remove('sel');armed=j;if(j)jacks[j].classList.add('sel')}
function tap(j){
  start();
  if(armed&&armed!==j&&connect(armed,j))arm(null);
  else if(j[0]==='i'&&j.slice(1) in S.patch){unplug(j.slice(1));arm(null)}
  else arm(armed===j?null:j);
}
addEventListener('pointermove',e=>{
  if(!drag)return;
  if(!drag.moved&&Math.hypot(e.clientX-drag.x,e.clientY-drag.y)<8)return;
  drag.moved=true;const r=main.getBoundingClientRect(),k=main.offsetWidth/r.width;
  if(!ghost){ghost=document.createElementNS('http://www.w3.org/2000/svg','path');ghost.setAttribute('stroke','#fff');ghost.style.pointerEvents='none'}
  ghost.setAttribute('d',curve(center(jacks[drag.from]),[(e.clientX-r.left)*k,(e.clientY-r.top)*k]));$('cables').appendChild(ghost);
});
addEventListener('pointerup',e=>{
  if(!drag)return;
  const {from,moved}=drag;drag=null;ghost?.remove();ghost=null;
  if(!moved)return tap(from);
  const to=document.elementFromPoint(e.clientX,e.clientY)?.closest('.jack')?.dataset.j;
  if(to){start();connect(from,to)}
});
$('unplug').onclick=()=>{S.patch={};for(let i=0;i<15;i++)send('patch',i,-1);persist();drawCables();arm(null)};

// ---- ingresso audio dal vivo (va in EXT AUDIO) ----
let stream,srcNode;
function liveOff(){stream?.getTracks().forEach(t=>t.stop());srcNode?.disconnect();stream=srcNode=null;$('live').classList.remove('on');$('dev').hidden=true}
async function liveOn(deviceId){
  await start();liveOff();
  try{
    stream=await navigator.mediaDevices.getUserMedia({audio:{deviceId:deviceId?{exact:deviceId}:undefined,echoCancellation:false,noiseSuppression:false,autoGainControl:false}});
  }catch(e){alert('Ingresso audio non disponibile: '+e.message);return}
  srcNode=ctx.createMediaStreamSource(stream);srcNode.connect(node);$('live').classList.add('on');
  const list=(await navigator.mediaDevices.enumerateDevices()).filter(d=>d.kind==='audioinput');
  const d=$('dev');d.replaceChildren(...list.map(x=>new Option(x.label||'Ingresso',x.deviceId)));
  d.value=stream.getAudioTracks()[0].getSettings().deviceId;d.hidden=false;
}
$('live').onclick=()=>stream?liveOff():liveOn();
$('dev').onchange=e=>{liveOn(e.target.value);e.target.blur()};

// ---- MIDI learn ----
const MKEY='pulso8-midi';let map={};try{map=JSON.parse(localStorage.getItem(MKEY))||{}}catch{}
let learning=false,pick=null,access=null;const last={};
for(const [m,el] of [['run',$('run')],['trig',$('trig')],['adv',$('adv')],['chain',$('chain')],...slots.map((s,i)=>['scene'+i,s.firstChild]),...steps.map((s,i)=>['step'+i,s.firstChild])]){
  el.dataset.m=m;el.isButton=true;el.midi=()=>el.click();
}
const target=m=>document.querySelector(`[data-m="${m}"]`);
const say=t=>{$('midimsg').textContent=t};
function labels(){
  document.querySelectorAll('[data-cc]').forEach(e=>e.removeAttribute('data-cc'));
  for(const [k,m] of Object.entries(map)){const [t,ch,n]=k.split(':');target(m)?.setAttribute('data-cc',`${t==='cc'?'CC':'Nota'} ${n} · ch ${+ch+1}`)}
}
const saveMap=()=>{try{localStorage.setItem(MKEY,JSON.stringify(map))}catch{};labels()};
function onMidi(e){
  const [st,n,v=0]=e.data,type=st&0xf0,ch=st&15;
  const note=type===0x90&&v>0;
  if(type!==0xb0&&!note)return;
  const key=`${note?'note':'cc'}:${ch}:${n}`;
  if(learning){
    if(!pick)return;
    for(const k in map)if(map[k]===pick)delete map[k];
    map[key]=pick;saveMap();say('Assegnato. Scegli un altro controllo, oppure premi di nuovo MIDI learn per finire.');
    target(pick).classList.remove('pick');pick=null;last[key]=v;return;
  }
  const el=map[key]&&target(map[key]);if(!el)return;
  // i pulsanti scattano una volta per pressione
  const press=note||(v>63&&!(last[key]>63));last[key]=v;
  if(el.isButton){if(press)el.midi()}else if(note&&el.dataset.m[0]==='s'){el.midi(v,true)}else el.midi(v,false);
}
async function openMidi(){
  if(access)return true;
  if(!navigator.requestMIDIAccess){say('Questo browser non supporta il MIDI: usa Chrome.');return false}
  try{access=await navigator.requestMIDIAccess()}catch{say('Accesso MIDI negato.');return false}
  const bind=()=>{for(const i of access.inputs.values())i.onmidimessage=onMidi};
  access.onstatechange=bind;bind();return true;
}
async function setLearn(on){
  if(on&&!await openMidi())return;
  learning=on;target(pick)?.classList.remove('pick');pick=null;
  document.body.classList.toggle('learn',on);$('midi').classList.toggle('on',on);$('midiclr').hidden=!on;
  say(on?(access.inputs.size?'Clicca un controllo, poi muovi una manopola o premi un tasto del controller. Canc = rimuovi, Esc = fine.':'Nessun controller MIDI trovato: collegalo ora.'):'');
  labels();fit();drawCables();
}
// in learn il clic sceglie il controllo senza azionarlo
for(const type of ['pointerdown','click','dblclick'])addEventListener(type,e=>{
  if(!learning)return;const el=e.target.closest?.('[data-m]');if(!el)return;
  e.preventDefault();e.stopPropagation();
  if(type!=='pointerdown')return;
  target(pick)?.classList.remove('pick');pick=el.dataset.m;el.classList.add('pick');
  say('In attesa del controller…');
},true);
addEventListener('keydown',e=>{
  if(!learning)return;
  if(e.key==='Escape')setLearn(false);
  else if((e.key==='Delete'||e.key==='Backspace')&&pick){for(const k in map)if(map[k]===pick)delete map[k];saveMap();say('Assegnazione rimossa.')}
});
$('midi').onclick=()=>setLearn(!learning);
$('midiclr').onclick=()=>{map={};saveMap();say('Tutte le assegnazioni MIDI rimosse.')};
if(!PLUGIN&&Object.keys(map).length)openMidi();

// il pannello si adatta alla finestra
const fit=()=>{const m=document.querySelector('main');m.style.zoom=1;m.style.zoom=Math.min(1.5,Math.max(.5,Math.min((innerWidth-24)/m.offsetWidth,(innerHeight-28)/m.offsetHeight)))};
addEventListener('resize',()=>{fit();drawCables()});fit();drawCables();

// ---- modalita' plugin ----
if(PLUGIN){
  const be=window.__JUCE__.backend;
  for(const id of ['midi','midiclr','live','save','load'])$(id).hidden=true;
  $('sync').hidden=false;
  $('sync').onchange=e=>{send('set','sync',+e.target.value);e.target.blur()};
  const wave=new Float32Array(4096);
  an={fftSize:4096,getFloatTimeDomainData:b=>b.set(wave)};scope();
  be.addEventListener('scope',d=>wave.set(d));
  be.addEventListener('step',v=>{cur=v&7;mark(cur);setRunUI(!!(v&8))});
  be.addEventListener('state',s=>{
    s.p.forEach((v,i)=>S.p[i]=Array.isArray(K.find(k=>k[0]===i)[6])?Math.round(v):v);
    S.pitch=s.pitch;S.vel=s.vel;S.patch={};s.patch.forEach((o,i)=>{if(o>=0)S.patch[i]=o});
    $('sync').value=s.sync;draws.forEach(f=>f());drawCables();
    s.used.forEach((u,i)=>{S.scenes[i].used=!!u;S.scenes[i].reps=s.reps[i]});curScene=s.scene;chainOn=!!s.chain;drawScenes();
    myNames=[...s.presets];listPresets();
  });
  send('ready');
}
