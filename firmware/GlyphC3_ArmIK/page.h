// Web control page for GlyphC3_ArmIK (served at "/"). Self-contained: no internet needed.
#pragma once
static const char PAGE_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Glyph arm</title>
<style>
:root{color-scheme:light dark;--bg:light-dark(#e9eaec,#141517);--panel:light-dark(#f7f7f8,#1c1e21);--ink:light-dark(#111214,#eceef0);--dim:light-dark(#5b6068,#9aa0a8);--line:light-dark(#c8cbd0,#34383d);--face:light-dark(#fff,#24272b);--acc:#ff4f00;--ok:light-dark(#17803d,#4ade80);--bad:light-dark(#c81e1e,#f87171);--blue:light-dark(#0b63c4,#62adff)}
*{box-sizing:border-box;min-width:0}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 system-ui,-apple-system,"Segoe UI",sans-serif}
.wrap{max-width:1120px;margin:0 auto;padding:12px}h1{font-size:22px;margin:0}
header{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:8px;margin-bottom:8px}
.pills{display:flex;flex-wrap:wrap;gap:6px}.pill{padding:2px 9px;border-radius:99px;border:1px solid var(--line);background:var(--panel);font-size:13px;font-variant-numeric:tabular-nums}
.pill.on{color:var(--ok);border-color:currentColor}.pill.bad{color:var(--bad);border-color:currentColor}.pill.run{background:var(--acc);color:#fff;border-color:var(--acc)}
.main{display:grid;grid-template-columns:minmax(0,1.3fr) minmax(0,1fr);gap:10px;align-items:start}@media(max-width:820px){.main{grid-template-columns:1fr}}
.panel{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:10px}
#top{width:100%;aspect-ratio:300/250;display:block;border-radius:8px;background:var(--face);cursor:crosshair;touch-action:manipulation}
button{font:inherit;min-height:42px;padding:4px 11px;border-radius:9px;border:1px solid var(--line);background:var(--face);color:var(--ink);cursor:pointer}
button:hover{border-color:var(--dim)}.go{background:var(--acc);border-color:var(--acc);color:#fff;font-weight:600}.warn{color:var(--bad);border-color:var(--bad)}
.bar{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px}
input[type=number],input[type=text],select{font:inherit;min-height:40px;padding:3px 7px;border-radius:8px;border:1px solid var(--line);background:var(--face);color:var(--ink);width:100%}
input[type=range]{width:100%;accent-color:var(--acc)}
.row{display:grid;grid-template-columns:84px minmax(0,1fr) 62px;align-items:center;gap:8px;margin:3px 0}.row label{color:var(--dim);font-size:14px}.row output{text-align:right;font-weight:600;font-variant-numeric:tabular-nums}
.xy{display:grid;grid-template-columns:1fr 1fr 1fr;gap:6px;align-items:end}.cap{font-size:12px;color:var(--dim);margin:4px 0 0}
.jog{display:grid;grid-template-columns:repeat(3,44px);gap:4px}.jog button{padding:0}
table{width:100%;border-collapse:collapse;font-size:13px;font-variant-numeric:tabular-nums}th,td{text-align:left;padding:4px 5px;border-bottom:1px solid var(--line)}th{color:var(--dim);font-weight:500}td.n{text-align:right}
td input,td select{min-height:34px;font-size:13px;padding:2px 5px}td button{min-height:34px;padding:0 7px;font-size:13px}
.tbl{overflow-x:auto}hr{border:0;border-top:1px solid var(--line);margin:10px 0}
details{background:var(--panel);border:1px solid var(--line);border-radius:12px;padding:0 10px;margin-top:8px}details[open]{padding-bottom:10px}summary{cursor:pointer;font-weight:600;min-height:42px;display:flex;align-items:center}
.fields{display:grid;grid-template-columns:repeat(auto-fill,minmax(130px,1fr));gap:6px}.fields label{font-size:12px;color:var(--dim)}
#log{height:180px;overflow:auto;background:#0f1113;color:#d7dde3;border-radius:8px;padding:6px 8px;font:12px/1.4 ui-monospace,Consolas,monospace;white-space:pre-wrap}
#msg{font-size:13px;min-height:19px;margin-top:6px}#msg.er{color:var(--bad)}
.pts{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:6px}.pts div{border:1px solid var(--line);border-radius:8px;padding:4px;font-size:12px;text-align:center;background:var(--face)}.pts button{min-height:32px;padding:0 6px;font-size:12px;margin:2px}
</style></head><body><span id="cc" hidden></span><div class="wrap">
<header><h1>Glyph arm</h1><div class="pills" id="pills"></div></header>
<div class="main">
<section class="panel">
 <canvas id="top" aria-label="Top view. Click to move the probe there."></canvas>
 <p class="cap">Click to move the IR probe (orange). Blue cross: home, all servos 90°. Blue tint: reachable at this heading.</p>
 <div class="bar"><button class="go" id="bOn">Power on</button><button class="warn" id="bOff">Limp (off)</button><button id="bStop">Stop</button><button id="bHome">Home</button><button id="bSq">Square</button><button id="bCi">Circle</button></div>
</section>
<section class="panel">
 <div class="xy"><div><label class="cap" for="tx">X mm</label><input type="number" id="tx" step="1" value="0"></div><div><label class="cap" for="ty">Y mm</label><input type="number" id="ty" step="1" value="0"></div><button class="go" id="bGo">Go</button></div>
 <div class="bar" style="align-items:center;gap:12px">
  <div class="jog"><span></span><button data-j="0,1" aria-label="Forward">↑</button><span></span><button data-j="-1,0" aria-label="Left">←</button><select id="js" aria-label="Jog step" style="padding:0"><option>1</option><option selected>5</option><option>10</option></select><button data-j="1,0" aria-label="Right">→</button><span></span><button data-j="0,-1" aria-label="Back">↓</button><span></span></div>
  <div class="jog" style="grid-template-columns:44px"><button id="zU" aria-label="Z up 1 mm">Z+</button><button id="zD" aria-label="Z down 1 mm">Z−</button></div>
 </div>
 <hr>
 <div class="row"><label for="rz">Z</label><input type="range" id="rz" min="-12" max="12" step="0.5"><output id="oz"></output></div>
 <div class="row"><label for="rh">Heading</label><input type="range" id="rh" min="-60" max="60" step="1"><output id="oh"></output></div>
 <div class="row"><label for="rg">Gripper</label><input type="range" id="rg" min="40" max="128" step="1"><output id="og"></output></div>
 <div class="row"><label for="rs">Speed</label><input type="range" id="rs" min="5" max="120" step="5"><output id="os"></output></div>
 <div id="msg" role="status"></div>
 <hr>
 <div class="tbl"><table><thead><tr><th>Hdr</th><th>Servo</th><th class="n">Angle</th><th class="n">Pulse</th><th>Set °</th><th>Power</th></tr></thead><tbody id="svt"></tbody></table></div>
 <p class="cap">IR <b id="ir">–</b> · limit <b id="lim">–</b></p>
</section></div>

<details><summary>Servo calibration (one line per servo)</summary>
 <p class="cap">Each servo has its own pulse at 0°, 90° and 180° (straight lines in between), a direction and soft limits. Defaults: MG995 500 / 1500 / 2500 µs, MG90S 500 / 1450 / 2400 µs.
 1) Power on in the home pose. 2) Nudge each servo until its joint sits exactly at home: the nudge moves all three pulses. 3) Check direction with a small Set ° change. 4) Optional: on a free servo, use Raw µs to find each end stop and type the 0° and 180° pulses. 5) Save. Show code lines prints the values to paste into SERVO_TABLE.</p>
 <div class="tbl"><table><thead><tr><th>Hdr</th><th>Role</th><th>Type</th><th>µs @0°</th><th>µs @90°</th><th>Nudge</th><th>µs @180°</th><th>Dir</th><th>Min°</th><th>Max°</th><th>Raw µs</th></tr></thead><tbody id="calt"></tbody></table></div>
 <div class="bar"><button class="go" id="bSave">Save to board</button><button id="bCode">Show code lines</button><button id="bDef">Load SERVO_TABLE + CAD geometry</button></div>
</details>
<details><summary>Geometry</summary><div class="fields" id="geo"></div><p class="cap">mm and degrees, from assembly.f3d. Probe offset and jaw angle are measured in the carriage frame (along / across the left link). Changes apply at once; Save keeps them.</p></details>
<details><summary>Taught points</summary><div class="pts" id="pts"></div><p class="cap">Teach stores the current probe pose. Save keeps points across restarts.</p></details>
<details><summary>Command console</summary><div class="xy" style="grid-template-columns:1fr auto"><input type="text" id="cmd" placeholder="e.g. RASTER 60 40 10, CAL, HELP" aria-label="Command"><button id="bCmd">Send</button></div><div id="log" role="log"></div></details>
</div>
<script>
const $=id=>document.getElementById(id),rad=d=>d*Math.PI/180,deg=r=>r*180/Math.PI,clamp=(v,a,b)=>Math.min(b,Math.max(a,v)),wrap=a=>((a+180)%360+360)%360-180;
const ROLES=['Left crank','Right crank','Turret yaw','Z rack','Gripper'],RK=['LEFT','RIGHT','YAW','Z','GRIP'],TY=['MG995','MG90S'];
let C=null,S=null,H=null,env=[],envKey='';
async function cmd(c){try{const r=await fetch('/api/cmd?c='+encodeURIComponent(c));const t=(await r.text()).trim();log('> '+c+(t?'\n'+t:''));const m=$('msg');m.textContent=t.split('\n').pop();m.className=/^ERR|^NO/m.test(t)?'er':'';return t}catch(e){log('! '+c+' failed');return''}}
function log(t){const l=$('log');l.textContent+=t+'\n';if(l.textContent.length>20000)l.textContent=l.textContent.slice(-15000);l.scrollTop=l.scrollHeight}
async function loadCfg(){try{C=await(await fetch('/api/config')).json()}catch(e){return}home();buildCal();buildGeo();buildPts();envKey='';$('rs').value=C.speed[0];$('os').textContent=C.speed[0]+' mm/s'}
// ---- kinematics: same as the firmware ----
function circ(A,ra,B,rb,sg){const dx=B[0]-A[0],dy=B[1]-A[1],d=Math.hypot(dx,dy);if(d<1e-9||d>ra+rb||d<Math.abs(ra-rb))return null;const a=(ra*ra-rb*rb+d*d)/(2*d),h=Math.sqrt(Math.max(0,ra*ra-a*a)),mx=A[0]+a*dx/d,my=A[1]+a*dy/d;return[mx-sg*h*dy/d,my+sg*h*dx/d]}
const off=phi=>{const g=C.geo,c=Math.cos(rad(phi)),s=Math.sin(rad(phi));return[g.OU*c-g.OV*s,g.OU*s+g.OV*c]};
function armFk(sL,sR){const g=C.geo,tL=rad(g.ZL+sL-90),tR=rad(g.ZR+sR-90),CL=[-g.D/2+g.L1*Math.cos(tL),g.L1*Math.sin(tL)],CR=[g.D/2+g.L1*Math.cos(tR),g.L1*Math.sin(tR)],P=circ(CL,g.L2,CR,g.L2,1);if(!P)return{CL,CR};
 const u=[(CL[0]-P[0])/g.L2,(CL[1]-P[1])/g.L2];return{CL,CR,P,T:[P[0]+g.E*u[0],P[1]+g.E*u[1]],link:deg(Math.atan2(u[1],u[0]))}}
function home(){const a=armFk(90,90);if(!a.P){H=null;return}const o=off(a.link);H={link0:a.link,probe:[a.T[0]+o[0],a.T[1]+o[1]]}}
const ch=r=>C.role.indexOf(r),lim=(r,a)=>{const c=C.cal[ch(r)];return a>=c[4]-.01&&a<=c[5]+.01};
function ikOk(x,y,psi){const g=C.geo;if(!H)return false;const phi=H.link0+psi,o=off(phi),T=[x+H.probe[0]-o[0],y+H.probe[1]-o[1]];
 const CL=circ([-g.D/2,0],g.L1,T,g.L2-g.E,1);if(!CL)return false;const k=g.L2/(g.L2-g.E),P=[CL[0]+(T[0]-CL[0])*k,CL[1]+(T[1]-CL[1])*k],CR=circ([g.D/2,0],g.L1,P,g.L2,-1);if(!CR)return false;
 const sL=90+wrap(deg(Math.atan2(CL[1],CL[0]+g.D/2))-g.ZL),sR=90+wrap(deg(Math.atan2(CR[1],CR[0]-g.D/2))-g.ZR),tL=g.ZL+sL-90,tR=g.ZR+sR-90;
 const la=deg(Math.acos(clamp(((CL[0]-P[0])*(CR[0]-P[0])+(CL[1]-P[1])*(CR[1]-P[1]))/(g.L2*g.L2),-1,1))),sY=90+wrap(phi-deg(Math.atan2(CL[1]-P[1],CL[0]-P[0])));
 return lim(0,sL)&&lim(1,sR)&&lim(2,sY)&&tL>=g.LMIN&&tR<=g.RMAX&&tL-tR>=g.GAP&&la>=g.LAMIN&&la<=g.LAMAX}
function fk(sv){if(!H)return null;const g=C.geo,s=r=>sv[ch(r)],a=armFk(s(0),s(1));if(!a.P)return a;
 const phi=a.link+s(2)-90,o=off(phi),f=rad(s(4)-90),grip=2*(g.BAR*Math.cos(f)+Math.sqrt(Math.max(0,g.LNK*g.LNK-Math.pow(g.BAR*Math.sin(f),2)))-g.PAD);
 return{...a,phi,grip,probe:[a.T[0]+o[0],a.T[1]+o[1]]}}
// ---- drawing ----
const V={x0:-150,x1:150,y0:-150,y1:100};let M=null;const CC={};
function css(v){if(!CC[v]){const e=$('cc');e.style.color=`var(${v})`;CC[v]=getComputedStyle(e).color}return CC[v]}
matchMedia('(prefers-color-scheme: dark)').addEventListener('change',()=>{for(const k in CC)delete CC[k]});
function draw(){const cv=$('top'),w=cv.clientWidth,h=cv.clientHeight,d=devicePixelRatio||1;if(cv.width!==Math.round(w*d)||cv.height!==Math.round(h*d)){cv.width=Math.round(w*d);cv.height=Math.round(h*d)}
 const g=cv.getContext('2d');g.setTransform(d,0,0,d,0,0);g.clearRect(0,0,w,h);if(!C||!S||!H)return;
 const sc=Math.min(w/(V.x1-V.x0),h/(V.y1-V.y0)),ox=(w-(V.x1-V.x0)*sc)/2,oy=(h-(V.y1-V.y0)*sc)/2,X=x=>ox+(x-V.x0)*sc,Y=y=>oy+(V.y1-y)*sc,B=p=>[X(p[0]-H.probe[0]),Y(p[1]-H.probe[1])];M={sc,ox,oy};
 const key=Math.round(S.psi)+JSON.stringify(C.geo)+JSON.stringify(C.cal)+C.role;if(key!==envKey){envKey=key;env=[];for(let y=V.y0+3;y<V.y1;y+=6)for(let x=V.x0+3;x<V.x1;x+=6)if(ikOk(x,y,Math.round(S.psi)))env.push([x,y])}
 g.fillStyle='rgba(98,173,255,.16)';for(const[x,y]of env)g.fillRect(X(x)-3*sc,Y(y)-3*sc,6*sc+.5,6*sc+.5);
 g.strokeStyle=css('--blue');g.lineWidth=2;g.beginPath();g.moveTo(X(0)-8,Y(0));g.lineTo(X(0)+8,Y(0));g.moveTo(X(0),Y(0)-8);g.lineTo(X(0),Y(0)+8);g.stroke();
 const k=fk(S.sv),seg=(P,Q,wd,col)=>{const[a,b]=B(P),[c,e]=B(Q);g.strokeStyle='rgba(0,0,0,.6)';g.lineWidth=wd+3;g.beginPath();g.moveTo(a,b);g.lineTo(c,e);g.stroke();g.strokeStyle=col;g.lineWidth=wd;g.stroke()};
 g.lineCap='round';const AL=[-C.geo.D/2,0],AR=[C.geo.D/2,0],[bx,by]=B([0,0]);g.fillStyle='rgba(20,20,24,.85)';g.fillRect(bx-26*sc,by-14*sc,52*sc,34*sc);
 if(k&&k.P){const ja=rad(k.phi+C.geo.JAW),c=Math.cos(ja),s=Math.sin(ja),hh=k.grip/2;seg([k.T[0]-c*120,k.T[1]-s*120],[k.T[0]+c*120,k.T[1]+s*120],4,'rgba(150,150,160,.6)');
  for(const q of[-1,1])seg([k.T[0]+q*c*hh,k.T[1]+q*s*hh],[k.T[0]+q*c*(hh+30),k.T[1]+q*s*(hh+30)],8,css('--blue'));
  seg(k.CL,k.P,6,'#d8dbe0');seg(k.CR,k.P,6,'#d8dbe0');seg(AL,k.CL,8,css('--acc'));seg(AR,k.CR,8,css('--acc'));
  const[tx,ty]=B(k.T);g.fillStyle='rgba(20,20,24,.85)';g.beginPath();g.arc(tx,ty,12*sc,0,7);g.fill();seg(k.T,k.probe,4,'#c0392b');
  const[px,py]=B(k.probe);g.beginPath();g.arc(px,py,6,0,7);g.fillStyle=css('--acc');g.fill()}
 else if(k){seg(AL,k.CL,8,css('--bad'));seg(AR,k.CR,8,css('--bad'))}
 g.fillStyle=css('--dim');g.font='11px system-ui';for(const x of[-100,-50,50,100])g.fillText(x,X(x)+3,12);for(const y of[-100,-50,50])g.fillText(y,3,Y(y)-3)}
$('top').onclick=e=>{if(!M)return;const r=$('top').getBoundingClientRect(),x=V.x0+(e.clientX-r.left-M.ox)/M.sc,y=V.y1-(e.clientY-r.top-M.oy)/M.sc;cmd(`XY ${x.toFixed(1)} ${y.toFixed(1)}`)};
// ---- controls ----
$('bOn').onclick=()=>{if(confirm('Is the arm in the home pose (cranks splayed 45°, gripper bar along the beam, rack mid-travel)? They power up one at a time, about 0.6 s apart. Limp (off) aborts.'))cmd('ON')};
$('bOff').onclick=()=>cmd('OFF');$('bStop').onclick=()=>cmd('STOP');$('bHome').onclick=()=>cmd('HOME');$('bSq').onclick=()=>cmd('SQUARE 80 50');$('bCi').onclick=()=>cmd('CIRCLE 25');
$('bGo').onclick=()=>cmd(`XY ${+$('tx').value} ${+$('ty').value}`);document.querySelectorAll('[data-j]').forEach(b=>b.onclick=()=>{const[a,c]=b.dataset.j.split(',').map(Number),s=+$('js').value;cmd(`JOG ${a*s} ${c*s}`)});
$('zU').onclick=()=>cmd('DZ 1');$('zD').onclick=()=>cmd('DZ -1');
$('rz').onchange=e=>cmd('Z '+e.target.value);$('rh').onchange=e=>cmd('HEAD '+e.target.value);$('rg').onchange=e=>cmd('GRIP '+e.target.value);
$('rs').onchange=e=>{cmd('SPEED '+e.target.value);$('os').textContent=e.target.value+' mm/s'};
$('rz').oninput=e=>$('oz').textContent=e.target.value+' mm';$('rh').oninput=e=>$('oh').textContent=e.target.value+'°';$('rg').oninput=e=>$('og').textContent=e.target.value+' mm';
$('bSave').onclick=async()=>{await cmd('SAVE');loadCfg()};$('bCode').onclick=()=>{document.querySelector('details:last-of-type').open=true;cmd('CAL')};
$('bDef').onclick=async()=>{if(confirm('Replace calibration and geometry with SERVO_TABLE and the CAD values? (Servos must be off. Not saved until you press Save.)')){await cmd('DEFAULTS');loadCfg()}};
$('bCmd').onclick=async()=>{const c=$('cmd').value.trim();if(!c)return;await cmd(c);$('cmd').value='';if(/^(GEO|TYPE|ROLE|P0|P90|P180|PULSES|CENTER|NUDGE|DIR|LIMITS|DEFAULTS|SAVE|TEACH|SPEED)/i.test(c))loadCfg()};$('cmd').onkeydown=e=>{if(e.key==='Enter')$('bCmd').click()};
function buildCal(){$('calt').innerHTML=C.cal.map((c,i)=>`<tr><td>S${i+1}<br><span class="cap">IO${C.pin[i]}</span></td>
 <td><select data-a="ROLE" data-i="${i}" aria-label="S${i+1} role">${RK.map((r,j)=>`<option value="${r}" ${C.role[i]===j?'selected':''}>${ROLES[j]}</option>`).join('')}</select></td>
 <td><select data-a="TYPE" data-i="${i}" aria-label="S${i+1} type">${TY.map((t,j)=>`<option ${C.type[i]===j?'selected':''}>${t}</option>`).join('')}</select></td>
 <td><input type="number" data-a="P0" data-i="${i}" value="${c[0]}" step="1" style="width:72px" aria-label="S${i+1} pulse at 0 degrees"></td>
 <td><input type="number" data-a="P90" data-i="${i}" value="${c[1]}" step="1" style="width:72px" aria-label="S${i+1} pulse at 90 degrees"></td>
 <td style="white-space:nowrap">${[-10,-1,1,10].map(v=>`<button data-n="${v}" data-i="${i}" aria-label="Nudge S${i+1} ${v} microseconds">${v>0?'+':''}${v}</button>`).join('')}</td>
 <td><input type="number" data-a="P180" data-i="${i}" value="${c[2]}" step="1" style="width:72px" aria-label="S${i+1} pulse at 180 degrees"></td>
 <td><button data-d="${i}" aria-label="Flip S${i+1} direction">${c[3]>0?'+':'−'}</button></td>
 <td><input type="number" data-l="lo" data-i="${i}" value="${c[4]}" step="1" style="width:56px" aria-label="S${i+1} min angle"></td><td><input type="number" data-l="hi" data-i="${i}" value="${c[5]}" step="1" style="width:56px" aria-label="S${i+1} max angle"></td>
 <td><input type="number" data-r="${i}" min="400" max="2600" step="10" placeholder="µs" style="width:72px" aria-label="S${i+1} raw pulse"></td></tr>`).join('')}
$('calt').onchange=async e=>{const el=e.target,i=+el.dataset.i+1;
 if(el.dataset.r!=null){if(!confirm(`Send a raw ${el.value} µs pulse to S${+el.dataset.r+1}? It ignores the linkage checks: only do this on a servo that can move freely.`)){el.value='';return}await cmd(`PULSE ${+el.dataset.r+1} ${el.value}`);return}
 if(el.dataset.a)await cmd(`${el.dataset.a} ${i} ${el.value}`);else if(el.dataset.l){const r=el.closest('tr');await cmd(`LIMITS ${i} ${r.querySelector('[data-l=lo]').value} ${r.querySelector('[data-l=hi]').value}`)}loadCfg()};
$('calt').onclick=async e=>{const b=e.target.closest('button');if(!b)return;if(b.dataset.n){await cmd(`NUDGE ${+b.dataset.i+1} ${b.dataset.n}`);loadCfg()}else if(b.dataset.d){const i=+b.dataset.d;await cmd(`DIR ${i+1} ${C.cal[i][3]>0?-1:1}`);loadCfg()}};
const GL={D:'Shaft spacing',L1:'Crank',L2:'Link',E:'Turret offset on link',ZL:'Left crank @90 (°)',ZR:'Right crank @90 (°)',OU:'Probe along link',OV:'Probe across link',JAW:'Jaw axis vs link (°)',BAR:'Grip bar half',LNK:'Grip link',PAD:'Jaw inset',PR:'Rack pitch radius',LAMIN:'Link angle min (°)',LAMAX:'Link angle max (°)',LMIN:'Left crank min (°)',RMAX:'Right crank max (°)',GAP:'Crank gap (°)',DWELL:'Raster dwell (ms)'};
function buildGeo(){$('geo').innerHTML=Object.keys(C.geo).map(k=>`<div><label for="g${k}">${GL[k]||k}</label><input type="number" id="g${k}" data-g="${k}" step="0.01" value="${C.geo[k]}"></div>`).join('')}
$('geo').onchange=async e=>{const k=e.target.dataset.g;if(k){await cmd(`GEO ${k} ${e.target.value}`);loadCfg()}};
function buildPts(){$('pts').innerHTML=C.pts.map((p,i)=>`<div>${i+1}<br>${p?`${p[0]}, ${p[1]}`:'–'}<br><button data-t="${i+1}">Teach</button>${p?`<button data-g="${i+1}">Go</button>`:''}</div>`).join('')}
$('pts').onclick=async e=>{const b=e.target;if(b.dataset.t){await cmd('TEACH '+b.dataset.t);loadCfg()}else if(b.dataset.g)cmd('GOTO '+b.dataset.g)};
function render(){if(!S||!C)return;const on=S.att.every(Boolean),any=S.att.some(Boolean),mv=S.mode!==0;
 $('pills').innerHTML=`<span class="pill ${S.st||mv?'run':on?'on':'bad'}">${S.st?'Powering up…':mv?'Moving':on?'Powered':any?'Partly on':'Limp'}</span><span class="pill">X ${S.x.toFixed(1)} Y ${S.y.toFixed(1)} Z ${S.z.toFixed(1)}</span>${S.ok?'':'<span class="pill bad">pose not valid</span>'}`;
 if(document.activeElement!==$('rz'))$('rz').value=S.z;$('oz').textContent=S.z.toFixed(1)+' mm';if(document.activeElement!==$('rh'))$('rh').value=S.psi;$('oh').textContent=S.psi.toFixed(0)+'°';
 if(document.activeElement!==$('rg'))$('rg').value=S.grip;$('og').textContent=S.grip.toFixed(0)+' mm';
 const tb=$('svt');if(tb.children.length!==5){tb.innerHTML=S.sv.map((_,i)=>`<tr><td>S${i+1}</td><td id="sr${i}"></td><td class="n" id="sa${i}"></td><td class="n" id="su${i}"></td><td><input type="number" id="si${i}" min="0" max="180" step="1" style="width:66px" aria-label="Set S${i+1} angle"></td><td><button id="sp${i}" style="min-width:52px"></button></td></tr>`).join('');
  S.sv.forEach((_,i)=>{$('si'+i).onchange=e=>cmd(`S ${i+1} ${e.target.value}`);$('sp'+i).onclick=()=>{if(S.att[i])cmd(`OFF ${i+1}`);else if(confirm(`Power S${i+1} (${ROLES[C.role[i]]}) at ${S.sv[i].toFixed(0)}°? It moves there at full speed, so check that joint is close to that angle.`))cmd(`ON ${i+1}`)}})}
 S.sv.forEach((a,i)=>{$('sr'+i).innerHTML=`${ROLES[C.role[i]]} <span class="cap">${TY[C.type[i]]}${S.att[i]?(S.raw[i]>0?' · raw':''):' · limp'}</span>`;$('sa'+i).textContent=a.toFixed(1)+'°';$('su'+i).textContent=S.us[i]+' µs';const inp=$('si'+i);if(document.activeElement!==inp)inp.value=a.toFixed(0);const pb=$('sp'+i);pb.textContent=S.att[i]?'Off':'On';pb.className=S.att[i]?'warn':'';pb.disabled=!!S.st});
 $('ir').textContent=`${S.ir} mV, ${S.irl?'LOW (detect)':'high'}`;$('lim').textContent=S.lim?'ACTIVE':'inactive';
 const m=$('msg');if(S.msg&&m.dataset.last!==S.msg){m.dataset.last=S.msg;m.textContent=S.msg;m.className=/^ERR/.test(S.msg)?'er':''}}
async function poll(){try{S=await(await fetch('/api/state')).json();render()}catch(e){}setTimeout(poll,200)}
(function loop(){draw();requestAnimationFrame(loop)})();
loadCfg().then(poll);
</script></body></html>)HTML";
