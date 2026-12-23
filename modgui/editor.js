/* SPDX-License-Identifier: GPL-3.0-or-later */
function(event, funcs) {
const data=event.data;
const meterURI="urn:plugarikehitys:a-stretch#meterFrame";
if(event.type==='change' && event.uri===meterURI){if(data.frame)data.frame(event.value);return}
if(event.type==='change' && data.receive){data.receive(event.symbol,event.value);return}
if(event.type!=='start')return;
const root=event.icon.find('.og-matrix')[0];
if(!root)return;
if(data.stopMeters)data.stopMeters();
// Listen only while the meter area can be seen. The DSP lease expires even
// on a lost socket. A hidden tab must never stop another tab's subscription.
function watchMeters(targets, uri, enabled, resume) {
    const seen=new Set();
    let timer=0, pending=0, live=false, intersecting=false;
    const supports=typeof funcs.patch_get==="function";
    function schedule(paint) {
        if(!live || pending || document.hidden)return;
        pending=requestAnimationFrame(()=>{
            pending=0;
            if(live && !document.hidden && root.isConnected && enabled())paint();
        });
    }
    function sync() {
        clearTimeout(timer);
        timer=0;
        const eligible=intersecting && !document.hidden && root.isConnected && enabled();
        const active=eligible && [...seen].some(el=>el.getClientRects().length &&
            getComputedStyle(el).visibility==="visible");
        if(!active && pending){cancelAnimationFrame(pending);pending=0;}
        const waking=active && !live;
        live=active;
        if(waking)resume(supports);
        if(eligible && (supports || !active)){
            if(active)try{funcs.patch_get(uri);}catch(e){ /* retry on the next heartbeat */ }
            timer=setTimeout(sync,900);
        }
    }
    function intersect(entries) {
        for(const entry of entries){
            if(entry.isIntersecting && entry.intersectionRatio>0)seen.add(entry.target);
            else seen.delete(entry.target);
        }
        const now=seen.size>0;
        if(now===intersecting)return;
        intersecting=now;
        if(now)document.addEventListener("visibilitychange",sync);
        else document.removeEventListener("visibilitychange",sync);
        sync();
    }
    const observer=typeof IntersectionObserver!=="undefined" ?
        new IntersectionObserver(intersect,{threshold:[0,.001]}) : null;
    if(observer)targets.forEach(el=>observer.observe(el));
    else queueMicrotask(()=>intersect(targets.map(target=>({target,isIntersecting:true,intersectionRatio:1}))));
    function dispose(){
        if(observer)observer.disconnect();
        document.removeEventListener("visibilitychange",sync);
        clearTimeout(timer);
        if(pending)cancelAnimationFrame(pending);
        live=false;
    }
    return {get live(){return live;},schedule,sync,dispose};
}
root.querySelector('#matrix').innerHTML='';
root.querySelector('#rack').innerHTML='';

const uid='og'+Math.random().toString(36).slice(2);
const $=s=>root.querySelector(s),all=s=>[...root.querySelectorAll(s)];
const names=['Low','Mid','Presence','Air'],freq=['< 80 Hz','80 Hz – 3 kHz','> 3 kHz','> 9 kHz'];
const defaults={route:1,active:true,u:-40,d:-24,mix:100,exciter:0,amount:0,output:0};
for(let i=0;i<4;i++) Object.assign(defaults,{['u'+i]:0,['d'+i]:0,['U'+i]:i>1,['D'+i]:true});
let v={...defaults};
// Keep the LV2 port in percent. The last notch adds 10% to the old maximum.
const dial=(k,n)=>k!=='exciter'?n:n<=110?n/11:10+(n-110)/10;
const percent=(k,n)=>k!=='exciter'?n:n<=10?11*n:110+(n-10)*10;
const control=(k,a,b,label)=>'<input type="range" min="'+a+'" max="'+b+'" step="'+(k==='exciter'?0.1:0.5)+'" data-k="'+k+'" aria-label="'+label+'"><output id="o'+k+'"></output>';
function cell(c,i){
 const name=c==='u'?'Upward Comp':'Dyno',tag=c.toUpperCase();
 if(i<0)return '<div class="'+c+'"><div class="titles"><h2>'+name+'</h2><div><button data-all="'+tag+'">All</button><button data-none="'+tag+'">'+(c==='u'?'Upper':'None')+'</button></div></div><div class="ctl"><small title="Band offsets '+(c==='u'?'±18':'±24 (Mid −24 to +36)')+' dB">Master<br>dBFS</small>'+control(c,c==='u'?-58:-60,c==='u'?-22:0,name+' master threshold')+'</div></div>';
 return '<div class="'+c+'"><div class="ctl"><button class="toggle" aria-label="'+names[i]+' '+name+'" data-on="'+tag+i+'"></button>'+control(c+i,c==="u"?-18:-24,c==="u"?18:i===1?36:24,names[i]+' '+name+' threshold offset')+'<div class="meter" title="'+name+' · '+names[i]+(c==='u'?' · −72 to 0 dBFS':' · Colour relative to band peak, −72 to 0 dB')+'"></div>'+'</div></div>';
}
for(let i=-1;i<4;i++)$('#matrix').insertAdjacentHTML('beforeend','<div class="lane '+(i<0?'master':'band')+'">'+cell('u',i)+'<div class="center">'+(i<0?'<nav aria-label="Dyno routing"><button>Pre</button><button>Parallel</button><button>Post</button></nav>':'<div><strong>'+names[i]+'</strong><span class="freq">'+freq[i]+'</span></div><div class="route"></div>')+'</div>'+cell('d',i)+'</div>');
for(let [k,label,color] of [['mix','Mix','var(--u)'],['exciter','Exciter','#e7d3a3'],['amount','Dyno amount','var(--d)'],['output','Output','#e5ecee']]){
 const knob='<div class="knob"><svg viewBox="0 0 72 72"><defs><linearGradient id="'+uid+k+'" x2="0" y2="1"><stop stop-color="#53606a"/><stop offset="1" stop-color="#1b2227"/></linearGradient></defs><g fill="none" stroke-width="4" stroke-linecap="round" transform="rotate(135 36 36)"><circle cx="36" cy="36" r="31" stroke="#101619" stroke-dasharray="146 200"/><circle class="arc" cx="36" cy="36" r="31" stroke="var(--c)"/></g><circle cx="36" cy="37" r="26" fill="#121619"/><circle cx="36" cy="35" r="24" fill="url(#'+uid+k+')" stroke="#68727b"/><path class="needle" d="M36 15v11" stroke="var(--c)" stroke-width="3" stroke-linecap="round"/></svg>';
 $('#rack').insertAdjacentHTML('beforeend','<div class="dial" style="--c:'+color+'">'+knob+control(k,k==='output'?-24:0,k==='output'?12:k==='exciter'?11:100,label).split('<output')[0]+'</div><div><label>'+label+'</label><output id="o'+k+'"></output></div></div>');
}
function diagram(i){
 let u=v.active&&v['U'+i]&&v.mix>0,d=v.active&&v['D'+i]&&v.amount>0;
 const node=(t,x,y)=>'<rect x="'+(x-42)+'" y="'+(y-8.5)+'" width="84" height="17" rx="4" fill="var(--'+t+')"/><text x="'+x+'" y="'+(y+3.5)+'" font-size="10" font-weight="600" fill="#14222a">'+(t==='u'?'Upward Comp':'Dyno')+'</text>';
 let lines='M3 20H197',nodes='',title='';
 if(u&&d&&v.route===1){lines='M3 20H41V10H159V20H197 M41 20V30H159V20';nodes=node('u',100,10)+node('d',100,30);title='Upward Comp and Dyno in parallel'}
 else if(u&&d){nodes=node(v.route?'u':'d',54,20)+node(v.route?'d':'u',146,20);title=v.route?'Upward Comp then Dyno':'Dyno then Upward Comp'}
 else if(u||d){nodes=node(u?'u':'d',100,20);title=u?'Upward Comp only':'Dyno only'}
 else{nodes='<rect x="75" y="10" width="50" height="20" fill="#131b20"/><text x="100" y="24" fill="#97a6ae" font-size="11">Bypass</text>';title='No band processing'}
 return '<svg viewBox="0 0 200 40" text-anchor="middle" role="img" aria-label="'+title+'"><path stroke="#84969f" stroke-width="1.5" fill="none" d="'+lines+'"/><circle cx="4" cy="20" r="3" fill="#84969f"/><path fill="#a2b0b6" d="M193 16l7 4-7 4z"/>'+nodes+'</svg>';
}
function draw(){
 $('#panel').classList.toggle('bypass',!v.active);$('#power').setAttribute('aria-pressed',v.active);$('.power-label').textContent=v.active?'Active':'Bypass';
 all('nav button').forEach((b,i)=>{b.classList.toggle('selected',v.route===i);b.setAttribute('aria-pressed',v.route===i)});
 let shared=names.some((_,i)=>v['U'+i]&&v['D'+i]);
 $('#hint').textContent=!v.active?'Bypassed · Dry signal only':!v.amount?'Dyno is silent. Raise Dyno amount to hear it.':!v.mix?'Mix is zero. Only Dyno can add colour.':!shared?'No shared bands. Routing changes affect bands with both processors enabled.':['Dyno shapes the band before Upward Comp detects and lifts it.','Upward Comp and Dyno each receive the original band.','Dyno receives the original band plus the mixed Upward Comp signal.'][v.route];
 all('[data-on]').forEach(b=>{let on=v[b.dataset.on];b.textContent=on?'On':'Off';b.setAttribute('aria-pressed',on);b.parentElement.classList.toggle('off',!on)});
 all('[data-all],[data-none]').forEach(b=>{let c=b.dataset.all||b.dataset.none;b.classList.toggle('selected',names.every((_,i)=>v[c+i]===!!(b.dataset.all||c==='U'&&i>1)))});
 all('input').forEach(b=>{
 const k=b.dataset.k,n=dial(k,v[k]),f=(n-b.min)/(b.max-b.min),knob=b.closest('.knob'),offset=/^[ud][0-3]$/.test(k);
 b.value=n;b.style.setProperty('--pct',f*100+'%');
 const calibration=/^d[0-3]$/.test(k)?[6,0,18,30][+k[1]]:0;
 let val=n+(offset?v[k[0]]:0)-calibration;
 let txt=k==='exciter'?val.toFixed(1)+' / 11':val.toFixed(knob&&k!=='output'&&Number.isInteger(val)?0:1)+(knob?(k==='output'?' dB':'%'):'');
 $('#o'+k).textContent=txt.replace('-','−');
 b.title=k==='exciter'?txt+' ('+v[k].toFixed(1)+'%)':txt+(knob?'':' dBFS')+(offset?'  ('+(n>0?'+':'')+n+' dB offset, +'+calibration+' dB sensitivity)':'');b.setAttribute('aria-valuetext',b.title);
 if(knob){knob.querySelector('.arc').setAttribute('stroke-dasharray',146*f+' 200');knob.querySelector('.needle').setAttribute('transform','rotate('+(270*f-135)+' 36 36)')}
 });
 if(meterEnabled()!==watching){watching=meterEnabled();display.sync();}
 if(!watching || display.live || typeof funcs.patch_get!=='function')paintMeters();
 all('.route').forEach((e,i)=>{
  const key=[v.active,v.route,v['U'+i],v['D'+i],!!v.amount,!!v.mix].join(',');
  if(e.dataset.route!==key){e.dataset.route=key;e.innerHTML=diagram(i);}
 });
}
all('nav button').forEach((b,i)=>b.onclick=()=>{v.route=i;commit()});
all('[data-on]').forEach(b=>b.onclick=()=>{let k=b.dataset.on;v[k]=!v[k];commit()});
all('[data-all],[data-none]').forEach(b=>b.onclick=()=>{
 if((b.dataset.all||b.dataset.none)==='U'){
  raw.mode=b.dataset.all?0:1;
  funcs.set_port_value('mode',raw.mode);
  for(const name of names){
   const port='enable_'+name.toLowerCase();
   if(raw[port]!==-1){raw[port]=-1;funcs.set_port_value(port,-1)}
  }
  refresh();
 }else{
  names.forEach((_,i)=>v['D'+i]=!!b.dataset.all);commit();
 }
});
all('input').forEach(b=>{
 const k=b.dataset.k;
 b.oninput=()=>{v[k]=percent(k,+b.value);commit()};
 b.ondblclick=()=>{v[k]=defaults[k];commit()};
 b.onpointerdown=e=>{
 e.preventDefault();b.focus({preventScroll:true});b.setPointerCapture(e.pointerId);let start=dial(k,v[k]),y=e.clientY;
 if(!b.closest('.knob')){
   let r=b.getBoundingClientRect();
   const slide=m=>{b.value=+b.min+(m.clientX-r.left)/r.width*(b.max-b.min);b.oninput()};
   slide(e); b.onpointermove=m=>{if(b.hasPointerCapture(m.pointerId))slide(m)};return;
 }
 b.onpointermove=m=>{if(!b.hasPointerCapture(m.pointerId))return;b.value=start+(y-m.clientY)*(b.max-b.min)/(m.shiftKey?1200:140);b.oninput()};
 };
});

const raw={}, map={u:'drive',d:'dyno_master',route:'dyno_route',amount:'dyno_amount',mix:'mix',exciter:'exciter',output:'output'};
const meters=all('.meter');
names.forEach((name,i)=>{
 const n=name.toLowerCase();
 map['U'+i]='enable_'+n;map['D'+i]='dyno_on_'+n;
 map['u'+i]='threshold_'+n;map['d'+i]='dyno_'+n;
});
const levelKeys=['added_','dyno_delta_'].flatMap(prefix=>names.map(name=>prefix+name.toLowerCase()));
const lastLevels=[];
const meterEnabled=()=>!!(v.active && names.some((_,i)=>(v['U'+i]&&v.mix)||(v['D'+i]&&v.amount)));
let watching=false;
const display=watchMeters(meters,meterURI,meterEnabled,managed=>{
 if(managed)for(const key of levelKeys)raw[key]=-72;
 paintMeters();
});
data.stopMeters=display.dispose;
data.frame=frame=>{
 if(!display.live || !Array.isArray(frame) || frame.length!==10 || frame[0]!==1 ||
    frame[1]!==8 || !frame.every(Number.isFinite))return;
 let changed=false;
 levelKeys.forEach((key,i)=>{
  const value=Math.max(-72,Math.min(0,frame[i+2]));
  if(raw[key]!==value){raw[key]=value;changed=true;}
 });
 if(changed)display.schedule(paintMeters);
};
function paintMeters(){
 meters.forEach((m,i)=>{
  const dyno=i%2===1, band=i>>1;
  const db=raw[(dyno?'dyno_delta_':'added_')+names[band].toLowerCase()]??-72;
  const enabled=dyno?v['D'+band]&&v.amount:v['U'+band]&&v.mix;
  const pct=v.active&&enabled?Math.max(0,Math.min(100,(db+72)*100/72)):0;
  if(lastLevels[i]!==pct){lastLevels[i]=pct;m.style.setProperty('--level',pct+'%');}
 });
}
function read(){
 v.active=!raw[':bypass'];
 for(const [k,sym] of Object.entries(map)){
  const value=raw[sym];
  if(k[0]==='U')v[k]=value==null||value<-.5?(raw.mode<.5||Number(k[1])>=2):value>=.5;
  else if(value!=null)v[k]=k==='u'?-40-value:k[0]==='D'?value>=.5:value;
 }
}
let previous;
function refresh(){read();previous={...v};draw()}
function commit(){
 const updates=[];
 for(const [k,sym] of Object.entries(map)){
  if(previous[k]===v[k])continue;
  const val=k==='u'?-40-v[k]:Number(v[k]);
  raw[sym]=val;updates.push([sym,val]);
 }
 refresh();
 updates.forEach(([sym,val])=>funcs.set_port_value(sym,val));
}
all('button:not(#power),input').forEach(b=>{
 for(const type of ['mousedown','touchstart','pointerdown','click'])b.addEventListener(type,e=>e.stopPropagation());
});
data.receive=(sym,val)=>{
 if(!sym||!Number.isFinite(val)||raw[sym]===val)return;
 raw[sym]=val;
 if(sym.startsWith('added_')||sym.startsWith('dyno_delta_')){
  display.schedule(paintMeters);
 }else refresh();
};
event.ports.forEach(p=>raw[p.symbol]=p.value);
refresh();
}
