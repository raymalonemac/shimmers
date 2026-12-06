(function(){
'use strict';
const $=id=>document.getElementById(id);
const clamp01=v=>v<0?0:v>1?1:v;
const NN=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
const nn=n=>NN[((Math.round(n)%12)+12)%12]+(Math.floor(Math.round(n)/12)-1);
const MODELS=['Modal','Sympathetic strings','Inharmonic string','FM voice','Quantized sympathetic','String + reverb'];
const MODELS_S=['MODAL','SYMPATHETIC','STRING','FM','QUANT. SYMP.','STRING+VERB'];
const FXS=['Formant','Chorus','Reverb','Formant 2','Ensemble','Reverb 2'];
const TEAL='#2fb8c4',ORANGE='#f0993c',RED='#dc3b63',GREEN='#7ee0a8';
const TCOL=[TEAL,ORANGE,RED];
const ID={STRUCTURE:0,BRIGHTNESS:1,DAMPING:2,POSITION:3,FREQUENCY:4,FM:5,MODEL:6,POLY:7,EASTER:8,FX:9,AUDIO_IN:10,NOTE_MODE:11};

const DEF={structure:.5,brightness:.5,damping:.5,position:.5,frequency:.5,trims:[0,0,0,0,0],lfo:.25,
  model:0,poly:1,easter:false,fx:0,noteMode:false,odd:true,even:true,vol:.8,inGain:1,oct:0,midiIn:''};
let P;
try{P=Object.assign(JSON.parse(JSON.stringify(DEF)),JSON.parse(localStorage.getItem('shimmers')||'{}'));}catch(e){P=JSON.parse(JSON.stringify(DEF));}
P.noteMode=false;
let saveT=0;
function save(){clearTimeout(saveT);saveT=setTimeout(()=>{try{localStorage.setItem('shimmers',JSON.stringify(P));}catch(e){}},300);}

/* ---------- audio ---------- */
let ctx=null,node=null,analyser=null,micSrc=null,micStream=null,lfoVal=0,lastNote=null;
const WASM_B64='__WASM__';
const WORKLET_SRC=__WORKLET__;
function b64(s){const b=atob(s),u=new Uint8Array(b.length);for(let i=0;i<b.length;i++)u[i]=b.charCodeAt(i);return u.buffer;}
function status(t,err){const s=$('status');s.textContent=t;s.className=err?'err':'';}
function post(m){if(node)node.port.postMessage(m);}
function pushAll(){
  post({t:'k',base:[P.structure,P.brightness,P.damping,P.position,P.frequency]});
  post({t:'trim',d:P.trims});post({t:'lfo',hz:P.lfo});
  post({t:'p',id:ID.MODEL,v:P.model});post({t:'p',id:ID.POLY,v:P.poly});
  post({t:'p',id:ID.EASTER,v:P.easter?1:0});post({t:'p',id:ID.FX,v:P.fx});
  post({t:'p',id:ID.AUDIO_IN,v:micSrc?1:0});post({t:'p',id:ID.NOTE_MODE,v:P.noteMode?1:0});
  post({t:'out',odd:P.odd,even:P.even,vol:P.vol,gain:P.inGain});
}
let starting=null;
function ensureAudio(){
  if(ctx){if(ctx.state!=='running')ctx.resume();return Promise.resolve();}
  if(starting)return starting;
  starting=(async()=>{
    try{
      const AC=window.AudioContext||window.webkitAudioContext;
      try{ctx=new AC({sampleRate:48000,latencyHint:'interactive'});}catch(e){ctx=new AC();}
      if(ctx.sampleRate!==48000)status('Running at '+ctx.sampleRate+' Hz; pitch may be off (the resonator expects 48 kHz).',true);
      const url=URL.createObjectURL(new Blob([WORKLET_SRC],{type:'text/javascript'}));
      await ctx.audioWorklet.addModule(url);
      node=new AudioWorkletNode(ctx,'shimmers',{numberOfInputs:1,numberOfOutputs:1,outputChannelCount:[2],processorOptions:{wasm:b64(WASM_B64)}});
      node.port.onmessage=ev=>{if(ev.data.lfo!=null)lfoVal=ev.data.lfo;};
      analyser=ctx.createAnalyser();analyser.fftSize=2048;
      node.connect(analyser);analyser.connect(ctx.destination);
      pushAll();
      if(ctx.state!=='running')await ctx.resume();
      if(ctx.sampleRate===48000)status('Sound on. Play the keys, strum, or turn on the mic.');
    }catch(e){status('Audio could not start: '+e.message,true);ctx=null;}
  })();
  return starting;
}
['pointerdown','keydown'].forEach(t=>addEventListener(t,()=>ensureAudio(),{capture:true}));

function playNote(n){
  ensureAudio().then(()=>{post({t:'note',n});});
  P.noteMode=true;lastNote=n;flashStrum();renderAll();show('NOTE',nn(n));
}
function strum(){ensureAudio().then(()=>post({t:'strum'}));flashStrum();show('STRUM',lastNote!=null&&P.noteMode?nn(lastNote):'—');}
async function toggleMic(){
  await ensureAudio();if(!ctx)return;
  if(micSrc){micSrc.disconnect();micStream.getTracks().forEach(t=>t.stop());micSrc=null;micStream=null;post({t:'p',id:ID.AUDIO_IN,v:0});renderAll();show('MIC IN','OFF');return;}
  try{
    micStream=await navigator.mediaDevices.getUserMedia({audio:{echoCancellation:false,noiseSuppression:false,autoGainControl:false}});
    micSrc=ctx.createMediaStreamSource(micStream);micSrc.connect(node);
    post({t:'p',id:ID.AUDIO_IN,v:1});renderAll();show('MIC IN','ON · tap or hum');
  }catch(e){status('Microphone not available: '+e.message,true);}
}

/* ---------- MIDI in (Chrome / Edge) ---------- */
let midi=null,midiPort=null;
function fillMidi(){
  const s=$('midiIn');s.innerHTML='';s.add(new Option(midi?'MIDI in — none':'MIDI in — n/a',''));
  if(midi)midi.inputs.forEach(p=>s.add(new Option(p.name,p.id)));
  if(midi&&!P.midiIn&&midi.inputs.size)P.midiIn=midi.inputs.values().next().value.id;
  s.value=midi&&midi.inputs.get(P.midiIn)?P.midiIn:'';bindMidi();
}
function bindMidi(){
  if(midiPort)midiPort.onmidimessage=null;
  midiPort=midi&&P.midiIn?midi.inputs.get(P.midiIn)||null:null;
  if(midiPort)midiPort.onmidimessage=ev=>{
    const [s,a,b]=ev.data,t=s&0xF0;
    if(t===0x90&&b>0)playNote(a);
    else if(t===0xE0){const v=((b<<7)|a)-8192;post({t:'bend',v:v/8192*2});}
  };
}
$('midiIn').onchange=e=>{P.midiIn=e.target.value;save();bindMidi();};
if(navigator.requestMIDIAccess)navigator.requestMIDIAccess().then(m=>{midi=m;m.onstatechange=fillMidi;fillMidi();},()=>fillMidi());else fillMidi();

/* ---------- panel geometry (fitted to the panel file's drill layer) ---------- */
const PW=1000,PH=1815;
const panel=$('panel');
function place(el,x,y,r){el.style.left=(x-r)/PW*100+'%';el.style.top=(y-r)/PH*100+'%';el.style.width=2*r/PW*100+'%';el.style.height=2*r/PH*100+'%';}
const COLX=[132.6,316.2,499.9,683.5,867.2];
function hwEl(cls,x,y,r){const d=document.createElement('div');d.className=cls;place(d,x,y,r);panel.appendChild(d);return d;}
COLX.forEach(x=>{hwEl('jk',x,1362.3,54);hwEl('jk',x,1568.5,54);});
hwEl('pbn',105.1,226.7,32);hwEl('pbn',894.8,226.8,32);
hwEl('ledh',194.3,224.4,14);hwEl('ledh',805.6,224.4,14);
[[105.8,41.5,13],[895.2,41.5,-21],[105.9,1771.7,37],[895.2,1771.5,-4]].forEach(([x,y,a])=>{const d=document.createElement('div');d.className='knurl';d.innerHTML='<i><b></b></i>';d.style.setProperty('--a',a+'deg');place(d,x,y,30);panel.appendChild(d);});

/* readout */
let readT=0;
function show(l,v){$('rl').textContent=l;$('rv').textContent=v;clearTimeout(readT);readT=setTimeout(idleRead,2400);}
function idleRead(){$('rl').textContent=P.noteMode?'NOTE':'PITCH (FREQUENCY)';$('rv').textContent=P.noteMode&&lastNote!=null?nn(lastNote):nn(12+P.frequency*60);}
function info(){
  const sep='<i>/</i>';
  $('info').innerHTML=[P.easter?'string synth · '+FXS[P.fx]:MODELS[P.model],'poly '+P.poly,P.noteMode?'notes':'frequency knob',micSrc?'mic in':'internal exciter'].join(sep);
  $('rs').innerHTML='MODEL <b>'+(P.easter?'SYNTH':MODELS_S[P.model])+'</b>';
  $('rs2').innerHTML='POLY <b>'+P.poly+'</b>';
}
const renders=[];
function renderAll(){renders.forEach(f=>f());info();}

/* ---------- 3D knob ---------- */
function knob(host,o){
  const el=document.createElement('div');el.className='mk';
  el.innerHTML='<div class="shadow"></div><div class="rot"><div class="sk"></div><div class="slots"></div></div><div class="hl"></div><div class="cap"></div><div class="rot"><div class="ptr"></div></div>';
  if(o.px){el.style.width=el.style.height=o.px+'px';el.style.position='relative';}else place(el,o.x,o.y,o.r);
  const rots=el.querySelectorAll('.rot');
  const curF=()=>o.values?Math.max(0,o.values.indexOf(o.get()))/(o.values.length-1):clamp01((o.get()-o.min)/(o.max-o.min));
  const angle=()=>o.angles?o.angles[Math.max(0,o.values.indexOf(o.get()))]:-150+curF()*300;
  const fmt=()=>o.fmt?o.fmt(o.get()):o.get();
  const locked=()=>!!(o.locked&&o.locked());
  function render(){const a=angle();rots.forEach(r=>r.style.transform='rotate('+a+'deg)');el.classList.toggle('locked',locked());}
  function apply(f){
    f=clamp01(f);let v;
    if(o.values)v=o.values[Math.round(f*(o.values.length-1))];
    else{v=o.min+f*(o.max-o.min);if(o.step)v=Math.round(v/o.step)*o.step;v=+Math.min(o.max,Math.max(o.min,v)).toFixed(4);}
    if(v!==o.get()){o.set(v);save();renderAll();}
    show(o.label,fmt());
  }
  let y0=0,f0=0;
  el.addEventListener('pointerdown',ev=>{
    if(locked()){show(o.label,'LOCKED');return;}
    el.setPointerCapture(ev.pointerId);y0=ev.clientY;f0=curF();show(o.label,fmt());el.classList.add('grab');
    const mv=e=>apply(f0+(y0-e.clientY)/(e.shiftKey?900:(o.values?120:230)));
    const up=()=>{el.classList.remove('grab');el.removeEventListener('pointermove',mv);el.removeEventListener('pointerup',up);el.removeEventListener('pointercancel',up);};
    el.addEventListener('pointermove',mv);el.addEventListener('pointerup',up);el.addEventListener('pointercancel',up);
  });
  el.addEventListener('wheel',e=>{if(locked())return;e.preventDefault();
    if(o.values){const i=o.values.indexOf(o.get())+(e.deltaY<0?1:-1);apply(i/(o.values.length-1));}
    else apply(curF()-e.deltaY/(e.shiftKey?6000:1500));},{passive:false});
  el.addEventListener('dblclick',()=>{if(locked())return;o.set(o.def);save();renderAll();show(o.label,fmt());});
  el.addEventListener('pointerenter',()=>show(o.label,fmt()));
  host.appendChild(el);renders.push(render);return el;
}

const pk=(key,o)=>Object.assign({get:()=>P[key],set:v=>{P[key]=v;sendKnobs();},def:DEF[key]},o);
const pct=v=>Math.round(v*100)+'%';
function sendKnobs(){post({t:'k',base:[P.structure,P.brightness,P.damping,P.position,P.frequency]});}

function hot(x,y,r,cls,fn,title){const d=document.createElement('div');d.className='hot '+(cls||'');place(d,x,y,r);if(title)d.title=title;if(fn)d.addEventListener('click',fn);panel.appendChild(d);return d;}
function led(x,y,r){const d=document.createElement('div');d.className='pled';place(d,x,y,r);panel.appendChild(d);return d;}
function setLed(d,c,v){d.style.setProperty('--c',c);d.style.opacity=v;}
function ring(x,y,r){const d=document.createElement('div');d.className='ring';place(d,x,y,r);panel.appendChild(d);return d;}
function setRing(d,c,on){d.style.setProperty('--c',c);d.classList.toggle('on',!!on);}


knob(panel,pk('frequency',{x:266.6,y:471.5,r:128,min:0,max:1,step:.001,label:'FREQUENCY',fmt:v=>nn(12+v*60)+(P.noteMode?' · transpose '+(Math.round(v*60)-30>0?'+':'')+(Math.round(v*60)-30):'')}));
knob(panel,pk('structure',{x:733,y:471.6,r:128,min:0,max:1,step:.001,label:'STRUCTURE',fmt:pct}));
knob(panel,pk('brightness',{x:163.5,y:855.8,r:104,min:0,max:1,step:.001,label:'BRIGHTNESS',fmt:pct}));
knob(panel,pk('damping',{x:499.6,y:855.7,r:104,min:0,max:1,step:.001,label:'DAMPING',fmt:pct}));
knob(panel,pk('position',{x:836.1,y:855.8,r:104,min:0,max:1,step:.001,label:'POSITION',fmt:pct}));
const TRIMN=['BRIGHTNESS LFO','FM (VIBRATO)','DAMPING LFO','STRUCTURE LFO','POSITION LFO'];
COLX.forEach((x,i)=>{const k=knob(panel,{x,y:1138.4,r:58,min:-1,max:1,step:.01,label:TRIMN[i],def:0,
  get:()=>P.trims[i],set:v=>{P.trims[i]=v;post({t:'trim',d:P.trims});},fmt:v=>(v>0?'+':'')+Math.round(v*100)+'%'});k.classList.add('trim');});

// polyphony button + LED + icons
const POLYS=[1,2,4];
const ledL=led(194.3,224.4,15),ledR=led(805.6,224.4,15);
const polyRings=[260,316,373].map((x,i)=>{const r=ring(x,228,25);hot(x,228,24,'',()=>setPoly(POLYS[i]));return r;});
function setPoly(v){P.poly=v;post({t:'p',id:ID.POLY,v});save();renderAll();show('POLYPHONY',v+(v===1?' voice':' voices'));}
hot(105.1,226.7,34,'btn',()=>setPoly(POLYS[(POLYS.indexOf(P.poly)+1)%3]),'Polyphony 1 / 2 / 4');
// model button + LED + icons (bonus models blink)
const modelRings=[627,683,739].map((x,i)=>{const r=ring(x,228,25);hot(x,228,24,'',()=>{
  if(P.easter){setFx(i===P.fx%3?(P.fx+3)%6:i);}else setModel(P.model%3===i?(P.model+3)%6:i);});return r;});
function setModel(v){P.model=v;post({t:'p',id:ID.MODEL,v});save();renderAll();show('MODEL',MODELS[v]);}
function setFx(v){P.fx=v;post({t:'p',id:ID.FX,v});save();renderAll();show('FX',FXS[v]);}
hot(894.8,226.8,34,'btn',()=>{if(P.easter)setFx((P.fx+1)%6);else setModel((P.model+1)%6);},'Resonator model');
renders.push(()=>{
  const pi=POLYS.indexOf(P.poly);polyRings.forEach((r,j)=>setRing(r,TCOL[j],j===pi));
  const m=P.easter?P.fx:P.model;modelRings.forEach((r,j)=>setRing(r,P.easter?'#a98bff':TCOL[j],j===m%3));
});

// jacks: STRUM, V/OCT, IN, ODD, EVEN (bottom row); CV row shows the LFO
const cvRings=COLX.map(x=>{const r=ring(x,1362.3,46);r.classList.add('jack');return r;});
const jr=COLX.map(x=>{const r=ring(x,1568.5,46);r.classList.add('jack');return r;});
hot(COLX[0],1568.5,48,'',()=>strum(),'Strum');
hot(COLX[1],1568.5,48,'',()=>{P.noteMode=!P.noteMode&&lastNote!=null;post({t:'p',id:ID.NOTE_MODE,v:P.noteMode?1:0});renderAll();show('V/OCT',P.noteMode?'played notes':'FREQUENCY knob');},'Pitch from played notes / FREQUENCY knob');
hot(COLX[2],1568.5,48,'',()=>toggleMic(),'Microphone in');
hot(COLX[3],1568.5,48,'',()=>{P.odd=!P.odd;sendOut();},'ODD output');
hot(COLX[4],1568.5,48,'',()=>{P.even=!P.even;sendOut();},'EVEN output');
function sendOut(){post({t:'out',odd:P.odd,even:P.even,vol:P.vol,gain:P.inGain});save();renderAll();
  show('OUTPUT',P.odd&&P.even?'stereo odd / even':P.odd||P.even?'mono mix':'muted');}
let strumT=0;function flashStrum(){strumT=performance.now();}
renders.push(()=>{setRing(jr[1],TEAL,P.noteMode);setRing(jr[2],ORANGE,!!micSrc);setRing(jr[3],'#5ef2c8',P.odd);setRing(jr[4],'#a98bff',P.even);});

/* ---------- side controls ---------- */
const segs=[];
function seg(host,opts,get,set){
  const w=document.createElement('div');w.className='seg';
  opts.forEach(([v,l])=>{const b=document.createElement('button');b.textContent=l;b.dataset.v=v;b.onclick=()=>{set(v);save();renderAll();};w.appendChild(b);});
  host.appendChild(w);renders.push(()=>w.querySelectorAll('button').forEach(b=>b.classList.toggle('on',b.dataset.v===String(get()))));
}
function sel(el,opts,get,set){
  el.innerHTML='';opts.forEach(([v,l])=>el.add(new Option(l,v)));
  el.value=String(get());el.onchange=()=>{set(el.value);save();renderAll();};
  renders.push(()=>{if(document.activeElement!==el)el.value=String(get());});return el;
}
function toggle(host,label,get,set){
  const b=document.createElement('button');b.textContent=label;b.onclick=()=>{set(!get());save();renderAll();};
  host.appendChild(b);renders.push(()=>b.classList.toggle('on',!!get()));return b;
}

function chips(host,opts,get,set){
  opts.forEach(([v,l])=>{const b=document.createElement('button');b.textContent=l;b.onclick=()=>set(v);host.appendChild(b);
    renders.push(()=>b.classList.toggle('on',get()===v));});
}
chips($('models'),MODELS.map((m,i)=>[i,m]),()=>P.easter?-1:P.model,v=>{if(P.easter){P.easter=false;post({t:'p',id:ID.EASTER,v:0});}setModel(v);});
chips($('polys'),[[1,'1'],[2,'2'],[4,'4']],()=>P.poly,setPoly);
chips($('easter'),[[true,'ON'],[false,'OFF']],()=>P.easter,v=>{P.easter=v;post({t:'p',id:ID.EASTER,v:v?1:0});save();renderAll();show('STRING SYNTH',v?'ON':'OFF');});
chips($('fxs'),FXS.map((f,i)=>[i,f]),()=>P.easter?P.fx:-1,v=>{if(!P.easter){P.easter=true;post({t:'p',id:ID.EASTER,v:1});}setFx(v);});

function sideKnob(label,o,color){
  const w=document.createElement('div');w.className='sf';if(color)w.style.setProperty('--c',color);
  w.innerHTML='<div class="sfv"></div><div class="sft"><div class="sfl"></div><div class="sfth"><i></i></div></div><div class="sfn"></div>';
  w.querySelector('.sfn').textContent=label;$('sideKnobs').appendChild(w);
  const tr=w.querySelector('.sft'),fl=w.querySelector('.sfl'),th=w.querySelector('.sfth'),vl=w.querySelector('.sfv');
  const fmt=()=>o.fmt?o.fmt(o.get()):o.get();
  function render(){const f=clamp01((o.get()-o.min)/(o.max-o.min));fl.style.height=f*100+'%';th.style.bottom=f*100+'%';vl.textContent=fmt();}
  function setFrom(ev){const r=tr.getBoundingClientRect();const f=clamp01(1-(ev.clientY-r.top)/r.height);
    let v=o.min+f*(o.max-o.min);if(o.step)v=Math.round(v/o.step)*o.step;v=+Math.min(o.max,Math.max(o.min,v)).toFixed(4);
    if(v!==o.get()){o.set(v);save();renderAll();}show(label,fmt());}
  tr.addEventListener('pointerdown',ev=>{tr.setPointerCapture(ev.pointerId);tr.classList.add('grab');setFrom(ev);
    const mv=e=>setFrom(e),up=()=>{tr.classList.remove('grab');tr.removeEventListener('pointermove',mv);tr.removeEventListener('pointerup',up);tr.removeEventListener('pointercancel',up);};
    tr.addEventListener('pointermove',mv);tr.addEventListener('pointerup',up);tr.addEventListener('pointercancel',up);});
  tr.addEventListener('dblclick',()=>{o.set(o.def);save();renderAll();show(label,fmt());});
  renders.push(render);
}

sideKnob('VOLUME',pk('vol',{min:0,max:1,step:.01,fmt:pct,set:v=>{P.vol=v;post({t:'out',odd:P.odd,even:P.even,vol:P.vol,gain:P.inGain});}}),'#16968c');
sideKnob('MIC GAIN',pk('inGain',{min:0,max:4,step:.05,fmt:v=>'×'+v.toFixed(2),set:v=>{P.inGain=v;post({t:'out',odd:P.odd,even:P.even,vol:P.vol,gain:P.inGain});}}),'#1fa9c2');
sideKnob('LFO RATE',pk('lfo',{min:.02,max:8,step:.01,fmt:v=>v.toFixed(2)+' Hz',set:v=>{P.lfo=v;post({t:'lfo',hz:v});}}),'#6a4fd6');

$('strum').onclick=()=>strum();
$('mic').onclick=()=>toggleMic();
renders.push(()=>{$('mic').classList.toggle('on',!!micSrc);});

/* ---------- keyboard ---------- */
const kb=$('kb'),keyEls={};
const WH=[0,2,4,5,7,9,11],BK={1:0,3:1,6:3,8:4,10:5};
function buildKb(){
  kb.innerHTML='';const base=48+12*P.oct;
  for(let o=0;o<2;o++)WH.forEach((s,i)=>{const n=base+o*12+s,k=document.createElement('div');k.className='wk';k.dataset.n=n;
    if(s===0){k.innerHTML='<span>'+nn(n)+'</span>';}kb.appendChild(k);keyEls[n]=k;});
  const top=base+24,k=document.createElement('div');k.className='wk';k.dataset.n=top;k.innerHTML='<span>'+nn(top)+'</span>';kb.appendChild(k);keyEls[top]=k;
  for(let o=0;o<2;o++)Object.entries(BK).forEach(([s,i])=>{const n=base+o*12+ +s,k=document.createElement('div');k.className='bk';k.dataset.n=n;
    k.style.left='calc('+((o*7+i+1)/15*100)+'% - 3.1%)';kb.appendChild(k);keyEls[n]=k;});
  $('octV').textContent=(P.oct>0?'+':'')+P.oct;
}
function keyDown(n){const k=keyEls[n];if(k){k.classList.add('dn');setTimeout(()=>k.classList.remove('dn'),180);}playNote(n);}
kb.addEventListener('pointerdown',e=>{const k=e.target.closest('[data-n]');if(k){e.preventDefault();keyDown(+k.dataset.n);}});
$('octDn').onclick=()=>{P.oct=Math.max(-3,P.oct-1);save();buildKb();};
$('octUp').onclick=()=>{P.oct=Math.min(3,P.oct+1);save();buildKb();};
const KEYMAP={KeyA:0,KeyW:1,KeyS:2,KeyE:3,KeyD:4,KeyF:5,KeyT:6,KeyG:7,KeyY:8,KeyH:9,KeyU:10,KeyJ:11,KeyK:12,KeyO:13,KeyL:14,KeyP:15,Semicolon:16};
addEventListener('keydown',e=>{
  if(e.repeat||e.metaKey||e.ctrlKey||e.altKey||e.target.tagName==='SELECT')return;
  if(e.code==='Space'){e.preventDefault();strum();return;}
  if(e.code==='KeyZ'){P.oct=Math.max(-3,P.oct-1);save();buildKb();return;}
  if(e.code==='KeyX'){P.oct=Math.min(3,P.oct+1);save();buildKb();return;}
  if(e.code in KEYMAP)keyDown(60+12*P.oct+KEYMAP[e.code]);
});

/* ---------- scope + LEDs ---------- */
const sc=$('scope'),sctx=sc.getContext('2d');let buf=null;
function fitViz(){const r=devicePixelRatio||1;sc.width=sc.clientWidth*r;sc.height=sc.clientHeight*r;}
addEventListener('resize',fitViz);fitViz();
function frame(){
  const now=performance.now(),W=sc.width,H=sc.height;
  sctx.clearRect(0,0,W,H);
  if(analyser){if(!buf)buf=new Float32Array(analyser.fftSize);analyser.getFloatTimeDomainData(buf);
    let z=0;for(let i=1;i<buf.length/2;i++)if(buf[i-1]<0&&buf[i]>=0){z=i;break;}
    sctx.strokeStyle='#6a4fd6';sctx.lineWidth=1.6*(devicePixelRatio||1);sctx.shadowColor='rgba(106,79,214,.35)';sctx.shadowBlur=4;sctx.beginPath();
    const N=Math.min(1024,buf.length-z);for(let i=0;i<N;i++){const x=i/N*W,y=H/2-buf[z+i]*H*.45;i?sctx.lineTo(x,y):sctx.moveTo(x,y);}sctx.stroke();sctx.shadowBlur=0;}
  // LEDs: poly / model colours; bonus models and string synth blink
  const blink=Math.floor(now/260)%2===0;
  setLed(ledL,TCOL[POLYS.indexOf(P.poly)],1);
  if(P.easter)setLed(ledR,TCOL[P.fx%3],P.fx>=3?(blink?1:.15):(Math.floor(now/130)%2?1:.25));
  else setLed(ledR,TCOL[P.model%3],P.model>=3?(blink?1:.15):1);
  // LFO glow on the CV jacks
  cvRings.forEach((r,i)=>{const d=P.trims[i];r.style.setProperty('--c',d>=0?'#5ef2c8':'#ff8fd1');r.style.opacity=Math.abs(d)*(0.35+0.65*(lfoVal*Math.sign(d||1)*.5+.5));});
  const st=Math.max(0,1-(now-strumT)/220);jr[0].style.setProperty('--c',GREEN);jr[0].style.opacity=st;
  $('lfoF').innerHTML='LFO <b>'+P.lfo.toFixed(2)+' Hz</b>';
  requestAnimationFrame(frame);
}

const EYE='<svg viewBox="0 0 24 24"><path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/></svg>';
const EYE_OFF='<svg viewBox="0 0 24 24"><path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/><path d="M4 20L20 4"/></svg>';
function setSolo(on){document.body.classList.toggle('solo',on);$('hideBtn').innerHTML=on?EYE_OFF:EYE;try{localStorage.setItem('shimmersSolo',on?'1':'');}catch(e){}if(!on)setTimeout(fitViz,30);}
$('hideBtn').innerHTML=EYE;
/* panel zoom 50–200% */
let zoom=1;try{zoom=+(localStorage.getItem('shimmersZoom')||1)||1;}catch(e){}
const zf=$('zf'),zl=zf.querySelector('.zl'),zt=zf.querySelector('.zt'),rack=document.querySelector('.rack');
function setZoom(z){zoom=Math.min(2,Math.max(.5,Math.round(z*100)/100));rack.style.setProperty('--z',zoom);
  const f=(zoom-.5)/1.5;zl.style.width=f*100+'%';zt.style.left=f*100+'%';$('zv').textContent=Math.round(zoom*100)+'%';
  try{localStorage.setItem('shimmersZoom',zoom);}catch(e){}
  setTimeout(()=>{try{fitViz();}catch(e){}},30);}
function zFrom(ev){const r=zf.getBoundingClientRect();setZoom(.5+clamp01((ev.clientX-r.left)/r.width)*1.5);}
zf.addEventListener('pointerdown',ev=>{zf.setPointerCapture(ev.pointerId);zf.classList.add('grab');zFrom(ev);
  const mv=e=>zFrom(e),up=()=>{zf.classList.remove('grab');zf.removeEventListener('pointermove',mv);zf.removeEventListener('pointerup',up);zf.removeEventListener('pointercancel',up);};
  zf.addEventListener('pointermove',mv);zf.addEventListener('pointerup',up);zf.addEventListener('pointercancel',up);});
zf.addEventListener('dblclick',()=>setZoom(1));
zf.addEventListener('wheel',e=>{e.preventDefault();setZoom(zoom-e.deltaY/1000);},{passive:false});
$('fitBtn').onclick=()=>setZoom(1);
setZoom(zoom);
$('hideBtn').onclick=()=>setSolo(!document.body.classList.contains('solo'));
try{if(localStorage.getItem('shimmersSolo'))setSolo(true);}catch(e){}

buildKb();renderAll();idleRead();requestAnimationFrame(frame);
})();
