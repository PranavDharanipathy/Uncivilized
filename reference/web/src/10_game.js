/* ================= HUD ================= */
const GLY={pad:{move:'L-stick',look:'R-stick',grabL:'LB',grabR:'RB',footL:'LT',footR:'RT',all:'X',leap:'A',drop:'B',sprint:'L3',use:'Y',throw:'D-pad ↓'},
  kbm:{move:'WASD',look:'Mouse',grabL:'Q',grabR:'E',footL:'Z',footR:'C',all:'F',leap:'Space',drop:'X',sprint:'Shift',use:'R',throw:'T'},
  touch:{move:'left thumb',look:'right thumb',grabL:'✋L',grabR:'✋R',footL:'🦶L',footR:'🦶R',all:'GRAB ALL',leap:'LEAP',drop:'LET GO',sprint:'full stick',use:'USE',throw:'THROW'}};
const g_=a=>`<kbd class="g ${lastDev==='pad'?'pad':''}">${GLY[lastDev][a]}</kbd>`;
const chipEls=[0,1,2,3].map(i=>$('c'+i));const chipKeys=['grabL','grabR','footL','footR'];let chipDev='';
function renderChips(){if(chipDev===lastDev)return;chipDev=lastDev;chipEls.forEach((e,i)=>{e.innerHTML=(i<2?ICON.hand:ICON.foot)+(lastDev==='touch'?`<span class="kb">${i%2?'R':'L'}</span>`:g_(chipKeys[i]))})}
const tele=$('poseTxt'),cmp=$('compass').getContext('2d'),att=$('att').getContext('2d');const DIRS=['N','NE','E','SE','S','SW','W','NW'];
let hudText='',hudState='';const _he=new THREE.Euler(0,0,0,'YXZ'),_hu=new V();
const fmt=(v,d=2,w=6)=>{const s=(v>=0?'+':'')+v.toFixed(d);return s.padStart(w,'\u2007')};
const ICONS={coconut:'🥥',banana:'🍌',peel:'🟫',fish:'🐟',shell:'🥥'};
function camPose(){_he.setFromQuaternion(camera.quaternion,'YXZ');_hu.set(0,1,0).applyQuaternion(camera.quaternion);
  return{yaw:((-_he.y/D2R)%360+360)%360,pitch:_he.x/D2R,roll:-_he.z/D2R,upY:_hu.y,rollRad:_he.z,pitchRad:_he.x}}
function hud(){
  if(screen!=='game')return;renderChips();
  const cp=camPose(),vf=P.fov,hf=2*Math.atan(Math.tan(vf*D2R/2)*camera.aspect)/D2R,p=camera.position,n=nGrips();
  $('pose').classList.toggle('hidden',S.readout==='off');$('pose').classList.toggle('compact',S.readout==='compact');
  $('cvig').style.opacity=S.comfort?clamp((smSpeed-2.5)/6,0,0.7).toFixed(2):0;
  if(S.readout!=='off')tele.innerHTML=`<span class="full"><span class="k">X</span><b>${fmt(p.x)}</b> <span class="k">Y</span><b>${fmt(p.y)}</b> <span class="k">Z</span><b>${fmt(p.z)}</b><br></span><span class="k">YAW</span> <b>${cp.yaw.toFixed(1).padStart(5,'\u2007')}°</b> ${DIRS[Math.round(cp.yaw/45)%8].padEnd(2,'\u2007')} <span class="k">PIT</span><b>${fmt(cp.pitch,1)}°</b><br><span class="k">ROLL</span><b>${fmt(cp.roll,1,7)}°</b> <span class="k">FOV</span> <b>${vf.toFixed(0)}°V·${hf.toFixed(0)}°H</b><span class="full"><br><span class="k">SPD</span> <b>${P.v.length().toFixed(1)}</b> m/s <span class="k">ω</span> <b>${(P.w.length()/D2R).toFixed(0)}</b>°/s <span class="k">FPS</span> <b>${fps.toFixed(0)}</b><br><span class="k">ALT</span> <b>${(P.x.y-groundProbe(P.x).y).toFixed(1)}</b> m <span class="k">${P.headDepth>0?'DEPTH':'TIME'}</span> <b>${P.headDepth>0?P.headDepth.toFixed(1)+' m':hhmm(TOD.h)}</b></span>`;
  const feetOnly=n>0&&!P.grips[0]&&!P.grips[1];
  const inv=n>0&&cp.upY<0?'UPSIDE DOWN · ':'';
  const stateTxt={climb:inv+'CLIMBING',swing:inv+(feetOnly?'SWINGING BY FEET':'SWINGING')+(P.swingAmp>0.12?` ${(P.swingAmp/D2R).toFixed(0)}°`:''),suspend:inv+`SUSPENDED · ${n} LIMBS`,ground:P.onBranch?'ON BRANCH':'ON GROUND',air:'AIRBORNE',swim:P.headDepth>0.15?'DIVING':'SWIMMING',down:P.slipT>0?'SLIPPING':'DOWN'}[P.mode];
  let h='';const held=P.held[1]||P.held[0],ic=itemCand[1]||itemCand[0];
  if(held){const k=held.type==='coconut'?(held.nut==='intact'?'smash it':held.nut==='cracked'&&held.water>0?'drink':'eat'):held.type==='banana'||held.type==='fish'?'eat':null;h=(k?`${g_('use')} ${k} · `:'')+`${g_('throw')} throw · ${g_(P.held[1]?'grabR':'grabL')} drop`}
  else if(ic){const what=ic.finger?'banana':ic.item.type==='coconut'?(ic.item.nut==='broken'?'coconut meat':'coconut'):ic.item.type;h=`${g_(itemCand[1]?'grabR':'grabL')} take the ${what}`}
  else if(P.mode==='climb')h=`${g_('move')} climb where you look · ${g_('leap')} leap off`;
  else if(P.mode==='swing')h=feetOnly?`${g_('move')} swing · ${g_('grabR')} grab with a hand · ${g_('leap')} drop`:`${g_('move')} swing · back brakes · ${g_('sprint')}+${g_('move')} along · ${g_('leap')} let fly`;
  else if(P.mode==='suspend')h=`${g_('move')} move along · ${g_('leap')} drop`;
  else if(P.mode==='swim')h=P.headDepth>0.15?`${g_('move')} swim where you look · ${g_('leap')} rise`:`${g_('move')} paddle · look down to dive · ${g_('use')} drink`;
  else if(P.mode==='down')h=`${g_('leap')} get up`;
  else{const ci=P.cand[1]?1:P.cand[0]?0:-1;h=ci>=0?`Hold ${g_(ci?'grabR':'grabL')} to grab${P.cand[0]&&P.cand[1]?` · ${g_('all')} all limbs`:''}`:P.mode==='air'?`Hold ${g_('grabR')} to catch`:`${g_('move')} walk · ${g_('sprint')} gallop · ${g_('leap')} jump`}
  if(h!==hudText){$('hText').innerHTML=h;hudText=h}if(stateTxt!==hudState){$('hState').textContent=stateTxt;hudState=stateTxt}
  for(let i=0;i<4;i++){chipEls[i].classList.toggle('grip',!!P.grips[i]);chipEls[i].classList.toggle('reach',!P.grips[i]&&!!P.cand[i]);
    const tb=$(['tLH','tRH','tLF','tRF'][i]);tb.classList.toggle('on',!!P.grips[i]||P.tog[i]);tb.classList.toggle('reach',!P.grips[i]&&!!P.cand[i])}
  $('cross').classList.toggle('ok',!!(P.cand[0]||P.cand[1]||ic)&&!P.grips[0]&&!P.grips[1]);
  // held items panel
  const showHeld=!!(P.held[0]||P.held[1]);$('held').classList.toggle('hidden',!showHeld&&!SV.on);
  [0,1].forEach(i=>{const el=$(i?'hR':'hL'),it=P.held[i];el.classList.toggle('on',!!it);el.querySelector('.ic').textContent=it?ICONS[it.type]:'✋';el.querySelector('.lb').textContent=it?(it.type==='coconut'?it.nut:it.type==='banana'&&it.ripe<0.45?'unripe':it.type):(i?'RIGHT':'LEFT')});
  $('hActs').innerHTML=held?`<span>${g_('use')} use</span><span>${g_('throw')} throw</span>`:'';
  // breath
  const oxy=$('oxy');oxy.style.display=P.oxy<0.999?'block':'none';oxy.firstChild.style.width=(P.oxy*100).toFixed(0)+'%';
  $('uw').style.opacity=camUnder>0?1:0;
  // survival meters
  $('surv').classList.toggle('hidden',!SV.on);if(SV.on){const m=(id,v)=>{const e=$(id);e.style.width=clamp(v,0,100).toFixed(0)+'%';e.classList.toggle('low',v<20)};m('mH',SV.health);m('mF',SV.food);m('mW',SV.water);m('mS',P.stam*100);$('sDay').textContent='Day '+SV.day;$('sClock').textContent=hhmm(TOD.h)+(TOD.rain>0.3?' ☂':'')}
  // compass
  const W=560,Hh=60,yawDeg=cp.yaw;cmp.clearRect(0,0,W,Hh);cmp.fillStyle='rgba(10,18,12,.5)';roundRect(cmp,0,0,W,Hh,20);cmp.fill();
  cmp.save();roundRect(cmp,0,0,W,Hh,20);cmp.clip();cmp.textAlign='center';cmp.font='700 20px Inter';
  for(let a=-75;a<=75;a+=5){const deg=Math.round(yawDeg/5)*5+a,x=W/2+(deg-yawDeg)*3.6,dd=((deg%360)+360)%360;cmp.globalAlpha=Math.max(0,1-Math.abs(x-W/2)/(W/2))*0.95;cmp.strokeStyle='#fff';cmp.lineWidth=2;
    cmp.beginPath();cmp.moveTo(x,0);cmp.lineTo(x,dd%15===0?14:7);cmp.stroke();
    if(dd%45===0){cmp.fillStyle=dd===0?'#ffc83d':'#fff';cmp.fillText(DIRS[dd/45],x,44)}else if(dd%15===0){cmp.font='600 15px Inter';cmp.fillStyle='rgba(255,255,255,.6)';cmp.fillText(dd,x,42);cmp.font='700 20px Inter'}}
  if(game.objPos){const dx=game.objPos.x-P.x.x,dz=game.objPos.z-P.x.z;const ob=((Math.atan2(dx,-dz)/D2R)%360+360)%360;let rel=((ob-yawDeg+540)%360)-180;const x=W/2+clamp(rel,-75,75)*3.6;cmp.globalAlpha=1;cmp.fillStyle='#ffc83d';cmp.beginPath();cmp.moveTo(x,50);cmp.lineTo(x+7,57);cmp.lineTo(x,64);cmp.lineTo(x-7,57);cmp.fill()}
  cmp.restore();cmp.globalAlpha=1;cmp.fillStyle='#ffc83d';cmp.beginPath();cmp.moveTo(W/2-8,0);cmp.lineTo(W/2+8,0);cmp.lineTo(W/2,10);cmp.fill();
  // attitude ball: true horizon from the camera's full orientation (shows inverted when upside down)
  if(S.readout!=='off'){const A=124,c=A/2;att.save();att.clearRect(0,0,A,A);att.beginPath();att.arc(c,c,c-1,0,TAU);att.clip();att.translate(c,c);att.rotate(cp.rollRad);const py=cp.pitchRad*80;
    att.fillStyle='#3e86c8';att.fillRect(-A,-A*3+py,A*2,A*3);att.fillStyle='#6a4a2b';att.fillRect(-A,py,A*2,A*3);att.strokeStyle='#fff';att.lineWidth=2;att.beginPath();att.moveTo(-A,py);att.lineTo(A,py);att.stroke();
    att.lineWidth=1.5;for(let k=-4;k<=4;k++){if(!k)continue;const y=py-k*10*D2R*80;att.beginPath();att.moveTo(-(k%2?8:14),y);att.lineTo(k%2?8:14,y);att.stroke()}
    att.restore();att.strokeStyle='#ffc83d';att.lineWidth=3.5;att.beginPath();att.moveTo(c-32,c);att.lineTo(c-12,c);att.lineTo(c,c+9);att.lineTo(c+12,c);att.lineTo(c+32,c);att.stroke();
    att.strokeStyle='rgba(255,255,255,.5)';att.lineWidth=2;att.beginPath();att.arc(c,c,c-2,0,TAU);att.stroke()}
  // waypoint
  const wp=$('wp');if(game.objPos){_tmp.copy(game.objPos).project(camera);const behind=_tmp.z>1;let x=(_tmp.x*0.5+0.5)*innerWidth,y=(-_tmp.y*0.5+0.5)*innerHeight;
    const m=46,off=behind||x<m||x>innerWidth-m||y<m||y>innerHeight-m;
    if(off){let dx=x-innerWidth/2,dy=y-innerHeight/2;if(behind){dx=-dx;dy=-dy;if(Math.abs(dy)<1)dy=1}const s=Math.min((innerWidth/2-m)/Math.abs(dx||1e-3),(innerHeight/2-m)/Math.abs(dy||1e-3));x=innerWidth/2+dx*s;y=innerHeight/2+dy*s;wp.querySelector('.a').style.transform=`rotate(${Math.atan2(dy,dx)+Math.PI/2}rad)`}
    wp.classList.toggle('off',off);wp.style.transform=`translate(${x}px,${y}px) translate(-50%,-50%)`;$('wpd').textContent=game.objPos.distanceTo(P.x).toFixed(0)+' m';wp.style.display=''}else wp.style.display='none';
}
function roundRect(c,x,y,w,h,r){c.beginPath();c.moveTo(x+r,y);c.arcTo(x+w,y,x+w,y+h,r);c.arcTo(x+w,y+h,x,y+h,r);c.arcTo(x,y+h,x,y,r);c.arcTo(x,y,x+w,y,r);c.closePath()}
let toastT=0;function toast(t,sub){const e=$('toast');e.innerHTML=t+(sub?`<small>${sub}</small>`:'');e.classList.add('show');toastT=2.2}
let lastToast='',lastToastT=-99;toastMaybe=(a,b)=>{if(a===lastToast&&gameTime-lastToastT<4)return;lastToast=a;lastToastT=gameTime;toast(a,b)};
function bumpFov(d){S.fov=clamp(S.fov+d,55,115);saveS();toast('FOV '+S.fov+'°')}
function cycleReadout(){S.readout={full:'compact',compact:'off',off:'full'}[S.readout];saveS();toast('Readout: '+S.readout)}

/* ================= ghost, haptics, adaptive resolution ================= */
const ghost=(()=>{const g=new THREE.Group();const m=new THREE.MeshBasicMaterial({color:C(0x86d8ff),transparent:true,opacity:0.38,depthWrite:false,toneMapped:false});
  const b=new THREE.Mesh(new THREE.SphereGeometry(0.22,16,10),m);b.scale.set(1,1.35,1);g.add(b);const h=new THREE.Mesh(new THREE.SphereGeometry(0.15,14,10),m);h.position.y=0.4;g.add(h);
  [-1,1].forEach(sd=>{const a=new THREE.Mesh(new THREE.CylinderGeometry(0.05,0.05,0.7,8),m);a.position.set(sd*0.26,0.35,0);a.rotation.z=sd*0.35;g.add(a)});g.visible=false;scene.add(g);return g})();
let rec=[],recT=0,ghostRun=null;
function rumble(strong,weak,ms){if(!S.haptics)return;try{const gp=readPad();if(gp&&gp.vibrationActuator&&gp.vibrationActuator.playEffect)gp.vibrationActuator.playEffect('dual-rumble',{duration:ms,strongMagnitude:strong,weakMagnitude:weak})}catch(e){}
  if(lastDev==='touch'&&navigator.vibrate){try{navigator.vibrate(Math.min(ms,35))}catch(e){}}}
let dpr=1,dprT=0;
function adaptRes(dt){if(screen!=='game')return;dprT+=dt;if(dprT<2)return;dprT=0;const mx=Math.min(devicePixelRatio,S.quality==='high'?2:1.25),mn=0.55;
  if(fps<42&&dpr>mn){dpr=Math.max(mn,dpr-0.15);renderer.setPixelRatio(dpr);resize()}else if(fps>57&&dpr<mx-0.01){dpr=Math.min(mx,dpr+0.1);renderer.setPixelRatio(dpr);resize()}}

/* ================= survival ================= */
let _jAmt=0,_jT=0;function jungleAmt(dt){_jT-=dt;if(_jT<=0){_jT=0.5;_jAmt=clamp(canopyAbove(P.x,20)*1.5,0,1)}return _jAmt}
const SV={on:false,day:1,health:100,food:85,water:85,cause:'',stats:{eaten:0,drunk:0,nuts:0,hurtBy:{}},sleepT:0,nextRain:0,rainLeft:0,alive:true,lastH:0,regenCd:0};
feed=(f,w,what)=>{SV.food=clamp(SV.food+f,0,100);SV.water=clamp(SV.water+w,0,100);SV.stats.eaten++};
drink=(w,what)=>{SV.water=clamp(SV.water+w,0,100);SV.stats.drunk++};
hurt=(amt,cause)=>{if(!SV.on){ev('hurt',{amt,cause});$('dmg').style.opacity=0.6;setTimeout(()=>$('dmg').style.opacity=0,200);return}
  SV.health-=amt;SV.regenCd=8;SV.stats.hurtBy[cause]=(SV.stats.hurtBy[cause]||0)+amt;AU.hurt();rumble(1,0.6,250);$('dmg').style.opacity=clamp(amt/40,0.3,0.9);setTimeout(()=>$('dmg').style.opacity=0,260);ev('hurt',{amt:Math.round(amt),cause});
  if(SV.health<=0&&SV.alive)die(cause)};
function die(cause){SV.alive=false;SV.health=0;game.state='dead';ev('death',{cause,day:SV.day});AU.fail();const best=store.get('survBest',0);const days=SV.day-1+clamp((TOD.h-6+24)%24/24,0,1);if(days>best)store.set('survBest',+days.toFixed(2));
  $('dWhy').textContent='Killed by '+cause+'.';$('dTitle').textContent=['Taken by the jungle','The island wins','Rest in peace, monkey'][(Math.random()*3)|0];
  $('dStat').innerHTML=`<div>Survived<b>${days.toFixed(1)} days</b></div><div>Meals<b>${SV.stats.eaten}</b></div><div>Best<b>${Math.max(best,days).toFixed(1)} d</b></div>`;setTimeout(()=>{if(game.state==='dead')showScreen('dead')},1500)}
function updateSurvival(dt){if(!SV.on||!SV.alive)return;
  const act=P.mode==='swim'?1.6:IN.sprint&&Math.hypot(IN.lx,IN.ly)>0.3?1.5:P.mode==='climb'?1.3:1;const dayScale=20/S.dayLen;
  SV.food-=dt*100/(9*60)*act*dayScale;SV.water-=dt*100/(6.5*60)*act*(TOD.sunI>1.5&&canopyAbove(P.x,20)<0.3?1.3:1)*dayScale;
  if(SV.food<=0){SV.food=0;SV.health-=dt*1.2;if(SV.health<=0)die('starvation')}
  if(SV.water<=0){SV.water=0;SV.health-=dt*1.8;if(SV.health<=0)die('thirst')}
  if(P.oxy<=0){SV.health-=dt*11;if(SV.health<=0)die('drowning')}
  const cold=TOD.night>0.6&&P.wet>0.4&&canopyAbove(P.x,20)<0.3;if(cold)SV.health-=dt*0.25;if(SV.health<=0&&SV.alive)die('the cold');
  SV.regenCd-=dt;if(SV.regenCd<=0&&SV.food>40&&SV.water>40&&SV.health<100)SV.health=Math.min(100,SV.health+dt*0.7);
  if(P.impact>9.5){hurt((P.impact-9.5)*9,P.lastImpactKind==='water'?'a belly flop':'a fall');P.impact=0}
  // weather
  SV.nextRain-=dt;if(SV.nextRain<=0&&SV.rainLeft<=0){SV.rainLeft=90+Math.random()*150;SV.nextRain=SV.rainLeft+200+Math.random()*400;ev('rain',{on:true});toastMaybe('Rain is coming','Wet branches are slippery')}
  if(SV.rainLeft>0){SV.rainLeft-=dt;TOD.rain=Math.min(1,TOD.rain+dt*0.05);TOD.coverT=0.95}else{TOD.rain=Math.max(0,TOD.rain-dt*0.04);TOD.coverT=0.45}
  // sleeping in the trees at night skips to dawn
  const night=TOD.h>19||TOD.h<5;
  if(IN.useHeld>1.2&&!P.held[0]&&!P.held[1]&&SV.sleepT<=0){const high=P.x.y-H(P.x.x,P.x.z)>4,inTree=(P.mode==='swing'||P.mode==='suspend'||P.mode==='climb'||P.onBranch)&&high;const jag=PRED.list.find(p=>p.kind==='jaguar');const safe=inTree&&!(jag&&jag.p.distanceTo(P.x)<35&&jag.state!=='roam');
    if(!night)toastMaybe('Not tired yet','Sleep at night, up in a tree');else if(!safe)toastMaybe('Too dangerous to sleep here','Climb high into a tree first');else{SV.sleepT=2.2;$('sleepFade').style.opacity=1;ev('sleep_start')}}
  if(SV.sleepT>0){SV.sleepT-=dt;if(SV.sleepT<=1.1&&SV.sleepT+dt>1.1){const hrs=((30-TOD.h)%24);TOD.h=6.2;SV.food=Math.max(0,SV.food-hrs*2.2);SV.water=Math.max(0,SV.water-hrs*2.6);SV.health=Math.min(100,SV.health+25);P.stam=1;SV.day++;ev('sleep',{hours:+hrs.toFixed(1)});toast('Day '+SV.day,'You slept safely until dawn')}if(SV.sleepT<=0)$('sleepFade').style.opacity=0}}
function advanceTime(dt){const prev=TOD.h;if(game.fixedH!=null){TOD.h=game.fixedH;return}TOD.h=(TOD.h+dt*24/(S.dayLen*60))%24;
  if(SV.on&&prev<6&&TOD.h>=6){SV.day++;ev('dawn',{day:SV.day});toast('Day '+SV.day,'You survived the night')}}

/* ================= missions & modes ================= */
const game={mode:null,state:'menu',time:0,tut:null,objPos:null,obj:'',prog:'',frac:0,ringIdx:0,ringsHit:0,result:null,lastMission:null,fixedH:9.5};
const distXZ=(a,b)=>Math.hypot(a.x-b.x,a.z-b.z);
const gripOn=(seg,minT,maxT)=>P.grips.some((g,i)=>g&&i<2&&g.seg===seg&&(minT===undefined||g.t>=minT)&&(maxT===undefined||g.t<=maxT));
const since=(type,t0,pred)=>EVENTS.some(e=>e.type===type&&e.t>=t0&&(!pred||pred(e.data||{})));
const T1front=new V(0,0,-6+0.45+0.75);T1front.y=H(T1front.x,T1front.z)+0.2;
const _spUp=new V();
const TRAINING=[
  {o:'Look around',tip:()=>`Use ${g_('look')} to look around — your head pose updates live in the top-right.`,check:c=>c.yawAcc>2.2},
  {o:'Walk to the tree',tip:()=>`${g_('move')} to knuckle-walk. Hold ${g_('sprint')} to gallop.`,pos:()=>T1front,check:()=>distXZ(P.x,T1front)<1.25},
  {o:'Grab the trunk with both hands',tip:()=>`Look at the trunk and hold ${g_('grabL')} + ${g_('grabR')} (or ${g_('all')}).`,pos:()=>TR.T1.at(1.2),check:()=>P.grips[0]&&P.grips[1]&&P.grips[0].seg&&P.grips[1].seg&&P.grips[0].seg.kind==='trunk'&&P.grips[1].seg.kind==='trunk'},
  {o:'Climb up to the branch',tip:()=>`Keep holding and push ${g_('move')} — you climb toward where you look. ${g_('move')} sideways circles the trunk.`,pos:()=>TR.T1.at(4.6),check:()=>P.mode==='climb'&&P.x.y>TR.T1.base.y+4.4},
  {o:'Grab the branch',tip:()=>`Let go with one hand, look at the branch and grab it.`,pos:()=>TR.B1.a.clone().lerp(TR.B1.b,0.3),check:()=>gripOn(TR.B1)},
  {o:'Let go of the trunk',tip:()=>`Release everything that's still on the trunk — hang from the branch.`,check:()=>gripOn(TR.B1)&&!P.grips.some(g=>g&&g.seg&&g.seg.kind==='trunk')&&(P.mode==='swing'||P.mode==='suspend')},
  {o:'Shimmy to the end',tip:()=>`Look along the branch, hold ${g_('sprint')} and push ${g_('move')} — hand over hand.`,pos:()=>TR.B1.b,check:()=>gripOn(TR.B1,0.8)},
  {o:'Build a swing',tip:()=>`Hold ${g_('move')} toward where you look — your hips pump the swing higher. Back brakes it.`,check:c=>{if(P.mode==='swing'){c.sw=Math.max(c.sw||0,P.swingAmp/D2R)}return(c.sw||0)>30}},
  {o:'Leap and catch the vine',tip:()=>`Face the vine, press ${g_('leap')}, and hold a grab button to catch it mid-air.`,pos:()=>TR.V1.a.clone().lerp(TR.V1.b,0.55),check:()=>P.grips.some(g=>g&&g.seg===TR.V1)},
  {o:'Drop to the ground',tip:()=>`Let go of everything (${g_('drop')}) and land.`,check:()=>P.mode==='ground'&&nGrips()===0&&!P.onBranch}];
const JPALM=PALMS[0],JBAN=BPLANTS[0],JROCK=BOULDERS[0];
const SKILLS=[
  {o:'Walk to the banana plant',tip:()=>`Banana plants grow huge bunches — the bananas curve up toward the light.`,pos:()=>JBAN.bunchTop,check:()=>distXZ(P.x,JBAN.base)<1.7},
  {o:'Pick a banana',tip:()=>`Look at the bunch and press ${g_('grabR')}. A hand that holds food can't grip.`,pos:()=>JBAN.bunchBot,check:c=>since('pick',c.t0,d=>d.what==='banana')},
  {o:'Eat it',tip:()=>`Press ${g_('use')} to peel and eat. Green ones are bitter.`,check:c=>since('eat',c.t0,d=>d.what==='banana')},
  {o:'Throw the peel away',tip:()=>`Press ${g_('throw')} — or ${g_('grabR')} to just drop it.`,check:c=>since('throw',c.t0,d=>d.what==='peel')||since('drop',c.t0,d=>d.what==='peel')},
  {o:'Step on the peel',tip:()=>`Walk over it fast. Careful…`,pos:()=>{const pe=ITEMS.filter(i=>i.type==='peel'&&i.state==='free').pop();return pe?pe.p:null},check:c=>since('slip',c.t0)},
  {o:'Climb the coconut palm',tip:()=>`Grab the trunk with everything (${g_('all')}) and climb toward the crown.`,pos:()=>JPALM.top,check:()=>P.grips.some(g=>g&&g.seg&&g.seg.kind==='palm')&&P.x.y>JPALM.top.y-2.2},
  {o:'Pick a coconut',tip:()=>`Look at a coconut and press a hand button. That hand is now full.`,pos:()=>{const n=ITEMS.find(i=>i.palm===JPALM&&i.state==='tree');return n?n.p:JPALM.top},check:c=>since('pick',c.t0,d=>d.what==='coconut')},
  {o:'Drop it from up there',tip:()=>`Press the hand holding it. From this high it will split open.`,check:c=>since('coconut_break',c.t0)},
  {o:'Eat the coconut meat',tip:()=>`Get down, pick up the broken coconut and press ${g_('use')}.`,pos:()=>{const n=ITEMS.find(i=>i.type==='coconut'&&i.nut==='broken'&&i.state==='free');return n?n.p:null},check:c=>since('eat',c.t0,d=>d.what==='coconut')},
  {o:'Bring a coconut down whole',tip:()=>`Drop the empty shell, climb back up, take another — and carry it down (or drop it from low).`,pos:()=>{const n=ITEMS.find(i=>i.palm===JPALM&&i.state==='tree');return n?n.p:JPALM.top},check:()=>[0,1].some(i=>P.held[i]&&P.held[i].type==='coconut'&&P.held[i].nut==='intact')&&P.mode==='ground'},
  {o:'Smash it on the rock',tip:()=>`Stand by the boulder and press ${g_('use')} a few times.`,pos:()=>JROCK.c,check:c=>since('coconut_crack',c.t0)},
  {o:'Drink the coconut water',tip:()=>`Press ${g_('use')} again.`,check:c=>since('drink',c.t0,d=>d.src==='coconut')},
  {o:'Hang upside down',tip:()=>`Jump and grab the bar with both hands, hold ${g_('footL')}+${g_('footR')} to swing your legs up, then let go with your hands.`,pos:()=>JS.bar.c,check:c=>{const fo=(P.grips[2]||P.grips[3])&&!P.grips[0]&&!P.grips[1];c.inv=fo&&_spUp.set(0,1,0).applyQuaternion(P.q).y<-0.5&&camPose().upY<0?(c.inv||0)+c.dt:0;return c.inv>0.5}},
  {o:'Swim across the pond',tip:()=>`Walk into the water and paddle. You float — keep your head up.`,pos:()=>new V(POND.x+5,POND_Y,POND.z),check:c=>{if(P.mode==='swim')c.swam=true;return c.swam&&distXZ(P.x,new V(POND.x+5,0,POND.z))<1.8}},
  {o:'Dive to the bottom',tip:()=>`Look down and swim. Watch your breath.`,pos:()=>new V(POND.x,POND_Y-2,POND.z),check:()=>P.headDepth>1.25},
  {o:'Climb out',tip:()=>`Swim to the bank and walk out.`,check:()=>P.mode==='ground'&&!P.inWater}];
const MISSIONS={
  training:{name:'Training',eye:'Training',desc:'Learn to walk, grab, climb, swing and leap — one move at a time.',tips:['Follow the yellow marker and the instructions top-left.','Limb chips at the bottom glow green when that limb can grab.'],h:9.5,
    spawn:()=>spawn(new V(0,H(0,2)+0.4,2),0,0.05)},
  skills:{name:'Jungle Skills',eye:'Training',desc:'Bananas, peels, coconuts, hanging upside down, swimming and diving.',tips:['Food fills a hand — that hand can\'t grip until you eat, throw or drop it.','Coconuts break if they fall far; whole ones crack on rock.'],h:10,
    spawn:()=>spawn(JS.spawn,Math.atan2(-(JBAN.base.x-JS.spawn.x),-(JBAN.base.z-JS.spawn.z)),0.05)},
  climb:{name:'First Climb',eye:'Mission 1',desc:'Climb the giant fig to the red flag at the very top.',tips:['Grab the trunk with every limb and push forward while looking up.','Gallop to the tree to save time.'],stars:[45,75],h:8,
    spawn:()=>spawn(new V(-15,H(-15,-6)+0.4,-6),0,0.1)},
  bananas:{name:'Golden Bananas',eye:'Mission 2',desc:'Collect all 12 golden bananas around the grove before time runs out.',tips:['Some hang under branches, some sit up the trunks, one is on a vine.','Glowing beams mark every one.'],stars:[120,170],limit:240,h:10.5,
    spawn:()=>spawn(new V(0,H(0,2)+0.4,2),0,0.05)},
  canopy:{name:'Canopy Crossing',eye:'Mission 3',desc:'Cross six trees through the canopy. Touch the ground and you start over.',tips:['Shimmy to the end of a branch, swing, then grab the next one.','Big gaps: leap and hold a grab button to catch.','Fly through the gold rings for style.'],stars:[60,110],h:16.5,
    spawn:()=>{const b=CR.bars[0];const p=b.a.clone().lerp(b.b,0.6);spawn(new V(p.x,p.y-0.95,p.z),-Math.PI/2,0.25,[[0,b,0.56],[1,b,0.64]])}},
  vines:{name:'Vine Swing',eye:'Mission 4',desc:'Leap from vine to vine across the pond. Fall in and you start over.',tips:['Face the next vine, leap, and keep a grab button held to catch it.','The gaps get wider as you go.'],stars:[22,40],h:17.6,
    spawn:()=>{const v=VS.vines[0];const p=v.a.clone().lerp(v.b,0.5);spawn(new V(p.x-0.42,p.y,p.z),-Math.PI/2,0.1,[[0,v,0.55],[1,v,0.62]])}},
  survival:{name:'Survival',eye:'Survival',desc:'Find food and fresh water, stay out of reach of predators, sleep high in the trees. How many days can you last?',
    tips:['Health, food, water and stamina are bottom-left. Stamina is your grip — when it runs out, you fall.','Fresh water: rivers, the lake, the pond, coconuts. Sea water makes you thirstier.','Jaguars hunt on the ground (mostly at night), the harpy eagle hunts in the open by day, crocodiles wait in the lake.','Sleep at night: hold '+'Use'+' while high up in a tree. Throwing things scares predators off.'],
    spawn:()=>{const B=BPLANTS[1+((Math.random()*(BPLANTS.length-1))|0)];const a=Math.random()*TAU;const x=B.x+Math.cos(a)*2.5,z=B.z+Math.sin(a)*2.5;spawn(new V(x,H(x,z)+0.45,z),Math.atan2(-(B.x-x),-(B.z-z)),0)}},
  free:{name:'Free Roam',eye:'Sandbox',desc:'The whole island: mountains, cliffs, river, lake, beaches.',spawn:()=>spawn(new V(0,H(0,2)+0.4,2),0,0.05)}};
const ORDER=['climb','bananas','canopy','vines'];
function startMission(id){const M=MISSIONS[id];game.mode=id;game.lastMission=id;game.time=0;game.result=null;game.ringIdx=0;game.ringsHit=0;game.vIdx=0;game.freeDone=false;
  game.tut=id==='training'||id==='skills'?{i:0,yawAcc:0,sw:0,t0:gameTime}:null;
  rec=[];recT=0;ghostRun=S.ghost&&ORDER.includes(id)?store.get('ghost_'+id,null):null;ghost.visible=false;
  GOLD.forEach(b=>{b.got=false;b.g.visible=id==='bananas'});
  rings.forEach(r=>{r.visible=id==='canopy';r.material.emissive.copy(C(0x8a5a00))});finishFlag.visible=id==='canopy';
  // time of day: missions have a set light; survival runs the clock; free roam per settings
  game.fixedH=id==='survival'?null:id==='free'?(S.freeTime==='cycle'?null:{day:11,sunset:17.7,night:23}[S.freeTime]):M.h;TOD.h=id==='survival'?7:game.fixedH??(id==='free'?9:TOD.h);TOD.rain=0;TOD.coverT=0.45;
  SV.on=id==='survival';Object.assign(SV,{day:1,health:100,food:85,water:85,alive:true,sleepT:0,nextRain:240+Math.random()*300,rainLeft:0,stats:{eaten:0,drunk:0,nuts:0,hurtBy:{}}});P.stamInf=!SV.on;P.stam=1;
  P.held.forEach((it,i)=>{if(it){scene.remove(it.g);it.state='gone'}P.held[i]=null});
  if(SV.on)makePredators();else hidePredators();
  M.spawn();game.state='play';$('oName').textContent=M.eye==='Training'?M.name:M.name;ev('mission_start',{id});showScreen('game');tryLock();
  if(id!=='training'&&id!=='skills')toast(M.name,id==='survival'?'Day 1 — find food and water':M.desc)}
function completeMission(){if(game.state!=='play')return;game.state='done';const M=MISSIONS[game.mode];const t=game.time;
  let stars=3;if(M.stars){stars=t<=M.stars[0]?3:t<=M.stars[1]?2:1}if(game.mode==='canopy'&&game.ringsHit<5)stars=Math.max(1,stars-1);
  const prev=BEST[game.mode];if(ORDER.includes(game.mode)){if(!prev||t<prev.time)store.set('ghost_'+game.mode,rec);if(!prev||stars>prev.stars||(stars===prev.stars&&t<prev.time)){BEST[game.mode]={stars,time:+t.toFixed(2)};store.set('best',BEST)}}
  ev('mission_complete',{id:game.mode,time:+t.toFixed(2),stars,rings:game.ringsHit});AU.win();
  game.result={stars,time:t};setTimeout(()=>{if(game.state==='done')showResult()},1200);toast(game.mode==='training'||game.mode==='skills'?'Training complete!':'Mission complete!')}
function failMission(why){if(game.state!=='play')return;game.state='fail';ev('mission_fail',{id:game.mode,why});AU.fail();$('fWhy').textContent=why;$('fTitle').textContent=['Oops!','So close!','Splat.'][(Math.random()*3)|0];setTimeout(()=>{if(game.state==='fail')showScreen('fail')},900)}
function runSteps(list,dt){const c=game.tut,s=list[c.i];c.dt=dt;   // checks count real game time, not frames
  if(s.check(c)){ev('step_complete',{i:c.i,name:s.o});AU.sel();c.i++;c.t0=gameTime;if(c.i>=list.length){completeMission();return null}toast('✓ '+s.o)}
  const s2=list[Math.min(c.i,list.length-1)];game.tip=s2.tip();game.objPos=s2.pos?s2.pos():null;return s2}
function updateMission(dt){
  if(game.state!=='play')return;game.time+=dt;const id=game.mode;game.objPos=null;let prog='',frac=0,obj='';
  const fmtT=t=>`${Math.floor(t/60)}:${String(Math.floor(t%60)).padStart(2,'0')}`;
  recT+=dt;if(recT>=0.1&&rec.length<12000){recT-=0.1;rec.push(+P.x.x.toFixed(2),+P.x.y.toFixed(2),+P.x.z.toFixed(2))}
  if(ghostRun){const f=game.time/0.1,i0=Math.floor(f)*3;if(i0+5<ghostRun.length){const k=f-Math.floor(f);ghost.position.set(lerp(ghostRun[i0],ghostRun[i0+3],k),lerp(ghostRun[i0+1],ghostRun[i0+4],k),lerp(ghostRun[i0+2],ghostRun[i0+5],k));ghost.visible=true}else ghost.visible=false}
  for(const b of GOLD){if(!b.g.visible||b.got)continue;let hit=P.x.distanceTo(b.p)<0.9;for(const l of LIMBS)if(l.vis.distanceTo(b.p)<0.4)hit=true;if(hit){b.got=true;b.g.visible=false;AU.banana();ev('banana',{set:'gold'});toast('🍌')}}
  if(id==='training'||id==='skills'){const list=id==='training'?TRAINING:SKILLS;const s=runSteps(list,dt);if(!s)return;obj=s.o;prog=`<span>Step <b>${game.tut.i+1}</b> / ${list.length}</span>`;frac=game.tut.i/list.length}
  else if(id==='climb'){obj='Reach the flag at the top';const d=flag.position.distanceTo(P.x);prog=`<span>Height <b>${Math.max(0,P.x.y-BIG.base.y).toFixed(1)}</b> / ${BIG.h} m</span><span>⏱ <b>${fmtT(game.time)}</b></span>`;frac=clamp((P.x.y-BIG.base.y)/BIG.h,0,1);
    game.objPos=P.x.distanceTo(BIG.base)>6&&P.mode!=='climb'?BIG.at(1.2):flag.position;if(d<2.4)completeMission()}
  else if(id==='bananas'){const got=GOLD.filter(b=>b.got).length,left=MISSIONS.bananas.limit-game.time;obj='Collect every golden banana';prog=`<span>🍌 <b>${got}</b> / ${GOLD.length}</span><span>⏱ <b>${fmtT(Math.max(0,left))}</b></span>`;frac=got/GOLD.length;
    let best=null,bd=1e9;for(const b of GOLD)if(!b.got){const d=b.p.distanceTo(P.x);if(d<bd){bd=d;best=b}}game.objPos=best?best.p:null;
    if(got===GOLD.length)completeMission();else if(left<=0)failMission('Time ran out with '+(GOLD.length-got)+' bananas left.')}
  else if(id==='canopy'){obj='Cross the canopy — don\'t touch the ground';
    while(game.ringIdx<rings.length&&P.x.x>CR.rings[game.ringIdx].x){const rp=CR.rings[game.ringIdx],hit=Math.hypot(P.x.y-rp.y,P.x.z-rp.z)<1.9;const r=rings[game.ringIdx];
      if(hit){game.ringsHit++;r.material.emissive.copy(C(0x2a8a10));AU.ring();ev('ring',{i:game.ringIdx})}else r.material.emissive.copy(C(0x222222));game.ringIdx++}
    prog=`<span>Rings <b>${game.ringsHit}</b> / ${rings.length}</span><span>⏱ <b>${fmtT(game.time)}</b></span>`;frac=clamp((P.x.x-18)/(CR.finish.b.x-18),0,1);
    game.objPos=game.ringIdx<rings.length?CR.rings[game.ringIdx]:CR.finish.b;
    if(P.grips.some(g=>g&&g.seg===CR.finish&&g.t>0.8))completeMission();else if(P.mode==='ground'&&!P.onBranch||P.mode==='swim')failMission('You touched the ground. Monkeys stay up top!')}
  else if(id==='vines'){obj='Swing across the pond';
    P.grips.forEach(g=>{if(g&&g.seg){const k=VS.vines.indexOf(g.seg);if(k>game.vIdx){game.vIdx=k;AU.ring();ev('vine',{i:k})}}});
    prog=`<span>Vine <b>${game.vIdx+1}</b> / ${VS.vines.length}</span><span>⏱ <b>${fmtT(game.time)}</b></span>`;frac=game.vIdx/(VS.vines.length-1);
    const nv=VS.vines[Math.min(game.vIdx+1,VS.vines.length-1)];game.objPos=nv.a.clone().lerp(nv.b,0.55);
    if(P.grips.some(g=>g&&g.seg===VS.finish))completeMission();else if(P.mode==='swim'||(P.mode==='ground'&&!P.onBranch))failMission(P.inWater?'Splash! Into the pond you go.':'You hit the ground.')}
  else if(id==='survival'){obj=SV.food<25?'Find food':SV.water<25?'Find fresh water':(TOD.h>18.5||TOD.h<5)?'Find a safe high branch to sleep':'Survive';
    prog=`<span>Day <b>${SV.day}</b></span><span>🕒 <b>${hhmm(TOD.h)}</b></span><span>Best <b>${store.get('survBest',0)}</b> d</span>`;frac=(TOD.h%24)/24}
  else if(id==='free'){obj='Explore the island';prog=`<span>🕒 <b>${hhmm(TOD.h)}</b></span>`;frac=(TOD.h%24)/24}
  game.obj=obj;game.prog=prog;game.frac=frac;
  const oText=game.tut?obj+`<div style="font:500 12.5px/1.4 Inter;color:#cfd9c7;margin-top:4px">${game.tip}</div>`:obj;
  if($('oText').dataset.v!==oText){$('oText').innerHTML=oText;$('oText').dataset.v=oText}
  if($('oProg').dataset.v!==prog){$('oProg').innerHTML=prog;$('oProg').dataset.v=prog}$('oBar').style.width=(frac*100).toFixed(1)+'%'}

/* ================= screens & menus ================= */
let focusI=0,items=[],prevScreen='title';
const SCREENS=['title','missions','brief','pause','settings','howto','result','fail','dead'];
function showScreen(name){SCREENS.forEach(s=>$(s).classList.toggle('hidden',s!==name));screen=name;
  $('hud').classList.toggle('hidden',name!=='game');$('touch').classList.toggle('hidden',!(name==='game'&&COARSE));
  body.visible=name==='game'||name==='pause'||name==='result'||name==='fail'||name==='dead';
  if(name!=='game'&&document.exitPointerLock&&locked())document.exitPointerLock();
  if(name==='missions')buildMissions();if(name==='settings')buildSettings();if(name==='title')updateTitle();
  const el=$(name);items=el?[...el.querySelectorAll('.mi')]:[];items.forEach((it,k)=>{it.onmouseenter=()=>setFocus(k)});setFocus(0);ev('screen',{name})}
function setFocus(i){if(!items.length)return;focusI=(i+items.length)%items.length;items.forEach((e,k)=>e.classList.toggle('focus',k===focusI))}
function nav(d){if(!items.length)return;setFocus(focusI+d);AU.ui()}
function navX(d){const it=items[focusI];if(it&&it.dataset.set){adjust(it.dataset.set,d);AU.ui()}}
function activate(){const it=items[focusI];if(it){AU.init();AU.sel();handleItem(it)}}
function back(){AU.ui();if(screen==='missions'||screen==='howto'&&prevScreen==='title'||screen==='brief'&&game.briefFrom==='title')showScreen('title');
  else if(screen==='brief')showScreen('missions');else if(screen==='settings'||screen==='howto')showScreen(prevScreen);else if(screen==='pause')resume()}
document.addEventListener('click',e=>{if(!trusted(e))return;const it=e.target.closest('.mi');if(!it)return;AU.init();handleItem(it)});
function handleItem(it){const act=it.dataset.act,set=it.dataset.set;if(set){adjust(set,1);return}if(it.dataset.mission){openBrief(it.dataset.mission,'missions');return}doAct(act)}
function doAct(a){switch(a){
  case'training':openBrief('training','title');break;case'skills':openBrief('skills','title');break;case'survival':openBrief('survival','title');break;
  case'missions':showScreen('missions');break;case'free':startMission('free');break;
  case'settings':prevScreen=screen;showScreen('settings');break;case'howto':prevScreen=screen;showScreen('howto');break;
  case'back':back();break;case'start':startMission(game.briefId);break;case'resume':resume();break;
  case'restart':startMission(game.mode);break;case'quit':game.state='menu';game.mode=null;SV.on=false;hidePredators();showScreen('title');break;
  case'retry':startMission(game.lastMission);break;
  case'next':{const i=ORDER.indexOf(game.lastMission);if(game.lastMission==='training')openBrief('skills','title');else if(game.lastMission==='skills')openBrief('climb','title');else if(i>=0&&i<ORDER.length-1)openBrief(ORDER[i+1],'missions');else showScreen('missions');break}}}
function openBrief(id,from){const M=MISSIONS[id];game.briefId=id;game.briefFrom=from;$('bEye').textContent=M.eye;$('bName').textContent=M.name;$('bDesc').textContent=M.desc;
  $('bTips').innerHTML=(M.tips||[]).map(t=>`<li>${t}</li>`).join('')+(M.stars?`<li>★★★ under ${M.stars[0]}s · ★★ under ${M.stars[1]}s</li>`:'')+(id==='survival'?`<li>Best so far: ${store.get('survBest',0)} days</li>`:'');showScreen('brief')}
function openPause(){if(screen!=='game')return;PRESS.length=0;setTimeout(()=>{try{window.focus()}catch(e){}},60);game.state=game.state==='play'?'paused':game.state;$('pName').textContent=MISSIONS[game.mode].name;$('pObj').textContent=game.obj||'';prevScreen='pause';showScreen('pause')}
function resume(){if(game.state==='paused')game.state='play';showScreen('game');tryLock()}
function showResult(){const r=game.result;const tut=game.mode==='training'||game.mode==='skills';$('rEye').textContent=tut?'Training complete':'Mission complete';
  $('rTitle').textContent=['','Made it!','Nice swing!','Apex primate!'][r.stars];
  $('rStars').innerHTML=[0,1,2].map(k=>k<r.stars?`<i style="animation-delay:${k*0.18}s">★</i>`:'★').join('');
  const best=BEST[game.mode];$('rStat').innerHTML=`<div>Time<b>${r.time.toFixed(1)}s</b></div>`+(game.mode==='canopy'?`<div>Rings<b>${game.ringsHit}/5</b></div>`:'')+(best?`<div>Best<b>${best.time.toFixed(1)}s</b></div>`:'');
  $('result').querySelector('[data-act=next]').textContent=game.mode==='training'?'Jungle Skills':game.mode==='skills'?'First mission':ORDER.indexOf(game.mode)<ORDER.length-1?'Next mission':'Missions';showScreen('result')}
function buildMissions(){$('mList').innerHTML=ORDER.map(id=>{const M=MISSIONS[id],b=BEST[id],s=b?b.stars:0;
  return`<div class="mi mcard" data-mission="${id}"><div class="top">${M.name}<span class="stars">${'<i>★</i>'.repeat(s)}${'★'.repeat(3-s)}</span></div><div class="desc">${M.desc}${b?` · best ${b.time.toFixed(1)}s`:''}</div></div>`}).join('')}
const SET=[['fov','Field of view',55,115,1,v=>v+'°'],['sens','Look sensitivity',0.3,2.5,0.05,v=>v.toFixed(2)+'×'],['stab','Head stabilisation',0,0.98,0.02,v=>Math.round(v*100)+'%'],
  ['dynFov','Speed FOV kick','b'],['inv','Invert look Y','b'],['gripMode','Grip buttons',['hold','toggle']],['assist','Grab assist','b'],['help','Grab target dots','b'],
  ['readout','Head-pose readout',['full','compact','off']],['comfort','Motion comfort mode','b'],['ghost','Ghost of best run','b'],['haptics','Rumble / vibration','b'],
  ['dayLen','Day length (min)',[10,20,40]],['freeTime','Free roam time',['cycle','day','sunset','night']],['quality','Graphics',['high','low']],['vol','Volume',0,1,0.05,v=>Math.round(v*100)+'%']];
function buildSettings(){$('sList').innerHTML=SET.map(([k,l,a,b,st,f])=>{const v=S[k];let val;
  if(a==='b')val=v?'On':'Off';else if(Array.isArray(a))val=String(v)[0].toUpperCase()+String(v).slice(1);else val=`<span class="track"><i style="width:${((v-a)/(b-a)*100).toFixed(0)}%"></i></span>${f(v)}`;
  return`<div class="mi row" data-set="${k}">${l}<span class="val">‹ ${val} ›</span></div>`}).join('');
  const el=$('settings');items=[...el.querySelectorAll('.mi')];items.forEach((it,k)=>{it.onmouseenter=()=>setFocus(k)})}
function adjust(k,d){const def=SET.find(s=>s[0]===k);const[,,a,b,st]=def;
  if(a==='b')S[k]=!S[k];else if(Array.isArray(a)){const i=a.indexOf(S[k]);S[k]=a[(i+d+a.length)%a.length]}else S[k]=+clamp(S[k]+d*st,a,b).toFixed(3);
  saveS();if(k==='quality')applyQuality();if(k==='vol')AU.vol(S.vol);const f=focusI;buildSettings();setFocus(f)}
function updateTitle(){let s=0;ORDER.forEach(id=>{s+=BEST[id]?BEST[id].stars:0});$('tStars').textContent=`${s} / ${ORDER.length*3} ★`;$('tSurv').textContent=store.get('survBest',0)?`Best: ${store.get('survBest',0)} days`:'How long can you last?';
  $('tFoot').innerHTML=COARSE?'<span>Tap to choose</span>':`<span><kbd class="g">↑↓</kbd> choose</span><span><kbd class="g">Enter</kbd> / <kbd class="g pad">A</kbd> select</span><span><kbd class="g">Esc</kbd> / <kbd class="g pad">B</kbd> back</span>`}
function menuInput(){
  for(const k of PRESS){if(k==='ArrowUp'||k==='KeyW')nav(-1);else if(k==='ArrowDown'||k==='KeyS')nav(1);else if(k==='ArrowLeft'||k==='KeyA')navX(-1);else if(k==='ArrowRight'||k==='KeyD')navX(1);
    else if(k==='Enter'||k==='Space')activate();else if(k==='Escape'||k==='Backspace')back()}
  PRESS.length=0;touchLimbTaps.length=0;
  const gp=readPad();if(gp){gpName=gp.id;const b=i=>!!(gp.buttons[i]&&gp.buttons[i].pressed),ed=i=>b(i)&&!gpPrev[i];const ay=gp.axes[1]||0,ax=gp.axes[0]||0;
    if(gp.buttons.some(x=>x&&x.pressed)||Math.abs(ay)>0.5||Math.abs(ax)>0.5)lastDev='pad';
    const now=performance.now();const sy=ay<-0.6?-1:ay>0.6?1:0,sx=ax<-0.6?-1:ax>0.6?1:0;
    if(ed(12))nav(-1);if(ed(13))nav(1);if(ed(14))navX(-1);if(ed(15))navX(1);
    if((sy||sx)&&now>gpRepeat){if(sy)nav(sy);if(sx)navX(sx);gpRepeat=now+(gpAxPrev.y===sy&&gpAxPrev.x===sx?140:320)}if(!sy&&!sx)gpRepeat=0;gpAxPrev={x:sx,y:sy};
    if(ed(0))activate();if(ed(1))back();if(ed(9)&&screen==='pause')resume();gpPrev=gp.buttons.map((_,i)=>b(i))}}
function applyQuality(){const hi=S.quality==='high';dpr=Math.min(devicePixelRatio,hi?2:1);renderer.setPixelRatio(dpr);renderer.shadowMap.enabled=hi;sun.castShadow=hi;
  sun.shadow.mapSize.set(2048,2048);if(sun.shadow.map){sun.shadow.map.dispose();sun.shadow.map=null}
  grassMesh.count=hi?grassMesh.instanceMatrix.count:Math.floor(grassMesh.instanceMatrix.count*0.5);
  scene.traverse(o=>{if(o.material){(Array.isArray(o.material)?o.material:[o.material]).forEach(m=>m.needsUpdate=true)}});resize()}

/* ================= telemetry (read-only snapshot for players' tools & tests) ================= */
const r3=v=>[+v.x.toFixed(3),+v.y.toFixed(3),+v.z.toFixed(3)];
function snapshot(){const n=nGrips(),cp=camPose();return JSON.parse(JSON.stringify({
  t:+gameTime.toFixed(3),screen,focus:items[focusI]?(items[focusI].dataset.act||items[focusI].dataset.mission||items[focusI].dataset.set||''):'',
  mode:game.mode,state:game.state,missionTime:+game.time.toFixed(2),objective:game.obj,objPos:game.objPos?r3(game.objPos):null,step:game.tut?game.tut.i:null,
  audio:{state:AU.ctx?AU.ctx.state:'none',counts:AU.counts},spinPeak:+((P.spinPeak||0)/D2R).toFixed(0),rawSpinPeak:+((P.rawSpinPeak||0)/D2R).toFixed(0),spinCtx:P.spinCtx||null,hold:{hands:P.hands||0,feet:P.feet||0,amp:+((P.swingAmp||0)/D2R).toFixed(1),pivot:r3(P.pivot)},eyePen:+(P.eyePen||0).toFixed(3),eyePenMax:+(P.eyePenMax||0).toFixed(3),ground:{kind:GP.kind,y:+GP.y.toFixed(3)},pose:{pos:r3(camera.position),body:r3(P.x),spine:r3(_hu.set(0,1,0).applyQuaternion(P.q)),chest:r3(new V(0,0,-1).applyQuaternion(P.q)),vel:r3(P.v),yaw:+cp.yaw.toFixed(2),pitch:+cp.pitch.toFixed(2),roll:+cp.roll.toFixed(2),upY:+cp.upY.toFixed(3),spin:+(P.w.length()/D2R).toFixed(1),fovV:+P.fov.toFixed(1),fovH:+(2*Math.atan(Math.tan(P.fov*D2R/2)*camera.aspect)/D2R).toFixed(1)},
  move:P.mode,grounded:P.grounded,onBranch:P.onBranch,inWater:P.inWater,headDepth:+P.headDepth.toFixed(2),oxygen:+P.oxy.toFixed(2),stamina:+P.stam.toFixed(2),
  grips:P.grips.map(g=>g?{kind:g.seg?g.seg.kind:g.kind,seg:g.seg?(g.seg.name||g.seg.id):g.kind,t:g.seg?+g.t.toFixed(3):0}:null),reach:P.cand.map(c=>!!c),reachSeg:P.cand.map(c=>c?(c.seg?(c.seg.name||c.seg.kind):c.kind):null),gripCount:n,
  held:P.held.map(it=>it?{type:it.type,nut:it.nut||null,water:it.water??null,ripe:it.ripe??null}:null),itemReach:itemCand.map(c=>c?(c.finger?'banana':c.item.type):null),
  nearFood:(()=>{let b=null,bd=1e9;for(const B of BPLANTS){if(!B.fingers.some(f=>!f.taken))continue;const d=Math.hypot(B.x-P.x.x,B.z-P.x.z);if(d<bd){bd=d;b=B}}return b&&bd<40?r3(b.bunchBot):null})(),items:ITEMS.filter(i=>i.state==='free'&&i.p.distanceTo(P.x)<40).map(i=>({type:i.type,nut:i.nut||null,p:r3(i.p)})),
  bananasVisible:GOLD.filter(b=>b.g.visible&&!b.got).map(b=>r3(b.p)),gold:GOLD.filter(b=>b.got).length,rings:game.ringsHit,vine:game.vIdx||0,ghost:ghost.visible,
  time:+TOD.h.toFixed(3),sunElev:+TOD.elev.toFixed(2),exposure:+TOD.exposure.toFixed(3),rain:+TOD.rain.toFixed(2),
  survival:SV.on?{day:SV.day,health:+SV.health.toFixed(1),food:+SV.food.toFixed(1),water:+SV.water.toFixed(1),alive:SV.alive}:null,
  predators:PRED.list.map(p=>({kind:p.kind,state:p.state,dist:+p.p.distanceTo(P.x).toFixed(1)})),dpr:+dpr.toFixed(2),result:game.result,
  device:lastDev,gamepad:gpName,settings:S,events:EVENTS.slice(-150),audit:Object.assign({},AUDIT),fps:+fps.toFixed(1)}))}
Object.defineProperty(window,'__telemetry',{value:()=>snapshot(),writable:false,configurable:false,enumerable:false});

/* ================= main loop ================= */
let last=performance.now(),acc=0,frame=0,fps=60,titleCamInit=false,camUnder=0,shade=0;const _tcp=new V(),_cwi={y:-1e9,kind:'',cur:new V(),fresh:true};
function loop(now){requestAnimationFrame(loop);let dt=Math.min(0.1,(now-last)/1000);last=now;fps+=(1/Math.max(dt,1e-3)-fps)*0.05;const t=now/1000;
  if(screen==='game'&&game.state!=='paused'){
    gather(dt);
    updateGaze(IN.yawD,IN.pitD,IN.rollIn*dt*1.2,IN.level,dt);head.copy(camera.position);
    if(frame%2===0){for(let i=0;i<4;i++)P.cand[i]=P.grips[i]||(i<2&&P.held[i])?null:findGrab(i,true);for(let i=0;i<2;i++)itemCand[i]=findItem(i)}
    acc+=dt;const j=IN.jump;let first=true;
    while(acc>=H_STEP){step(H_STEP);gameTime+=H_STEP;if(first){IN.jump=false;first=false}acc-=H_STEP}
    IN.jump=j;
    advanceTime(dt);updateSurvival(dt);
    // stepping on a banana peel
    if(P.mode==='ground'&&Math.hypot(P.v.x,P.v.z)>0.9)for(const it of ITEMS){if(it.type!=='peel'||it.state!=='free'||it.age>it.life*0.85)continue;if((it.slipCd||0)>gameTime)continue;
      let on=Math.hypot(it.p.x-P.x.x,it.p.z-P.x.z)<0.36&&Math.abs(it.p.y-P.x.y)<0.7;for(const l of LIMBS)if(Math.hypot(l.vis.x-it.p.x,l.vis.z-it.p.z)<0.16&&Math.abs(l.vis.y-it.p.y)<0.25)on=true;  // a hand or foot lands on it
      if(on){it.slipCd=gameTime+3;slip();break}}
    updateItems(dt);ripenBananas(dt);
    updateVines(dt);sfxFrame(dt);updateCamera(dt);updateBody(dt,t);updateMission(dt);updatePredators(dt);
    if(frame%2===0){updateFish(dt*2,P.x,P.inWater);updateBirds(dt*2,P.x)}
    AU.update(P.v.length(),TOD.night>0.5,TOD.rain,camUnder>0,P.inWater?1:Math.max(0,1-Math.max(0,P.x.y-Math.max(waterInfo(P.x.x,P.x.z).y,-50))/12),{alt:P.x.y-H(P.x.x,P.x.z),jungle:jungleAmt(dt),health:SV.on?SV.health/100:undefined});adaptRes(dt);
  }else{
    if(screen!=='loading')menuInput();
    if(['title','missions','brief','settings','howto'].includes(screen)){ // cinematic flythrough at golden hour
      TOD.h=15.8;const a=t*0.05;_tcp.set(12+Math.cos(a)*20,H(12,-8)+8+Math.sin(t*0.13)*2.5,-8+Math.sin(a)*16);
      for(let it=0;it<2;it++)for(const sg of query(_tcp,4)){const t2=segT(_tcp,sg);segPt(sg,t2,_pt);_tmp.subVectors(_tcp,_pt);const d=_tmp.length(),m=sg.r+1.6;if(d<m&&d>1e-4)_tcp.addScaledVector(_tmp,(m-d)/d)}
      if(!titleCamInit){camera.position.copy(_tcp);titleCamInit=true}camera.position.lerp(_tcp,Math.min(1,dt*1.5));camera.lookAt(10+Math.cos(a+0.9)*6,H(10,-7)+7,-7+Math.sin(a+0.9)*5);camera.fov=70;camera.updateProjectionMatrix();
      if(frame%2===0){updateBirds(dt*2,camera.position);updateFish(dt*2,camera.position,false)}}}
  // world & light
  const cwi=waterInfo(camera.position.x,camera.position.z,_cwi);camUnder=cwi.y>-1e8?Math.max(0,cwi.y-camera.position.y):0;
  if(frame%6===0)shade+=(canopyAbove(camera.position,25)-shade)*0.5;
  updateSky(dt,camera.position,shade,camUnder);updateWaterUniforms();
  const ld=sun.userData.dir||TOD.sunDir,ctr=screen==='game'?P.x:camera.position,tx=60/2048;
  sun.target.position.set(Math.round(ctr.x/tx)*tx,Math.round(ctr.y/tx)*tx,Math.round(ctr.z/tx)*tx);sun.position.copy(sun.target.position).addScaledVector(ld,120);
  PART.update(dt);RAIN.update(dt,camera.position,TOD.rain);FLIES.update(t,camera.position,TOD.night);
  GOLD.forEach(b=>{if(b.g.visible){b.g.children[0].rotation.y=t*1.5;b.g.position.y=b.p.y+Math.sin(t*2+b.p.x)*0.05}});
  rings.forEach((r,i)=>{if(r.visible)r.rotation.z=t*0.5+i});
  [flag,finishFlag].forEach(f=>{if(!f.visible)return;const cl=f.userData.cloth,pa=cl.geometry.attributes.position,b=f.userData.base;for(let i=0;i<pa.count;i++){const x=b[i*3];pa.setZ(i,Math.sin(x*5-t*6)*0.08*x)}pa.needsUpdate=true});
  beacon.visible=!!(screen==='game'&&game.objPos&&game.mode!=='free'&&game.mode!=='survival');if(beacon.visible){beacon.position.copy(game.objPos);beacon.position.y-=0.2;beacon.userData.ring.scale.setScalar(1+Math.sin(t*3)*0.15)}
  motes.position.copy(camera.position);motes.rotation.y=t*0.02;
  if(toastT>0){toastT-=dt;if(toastT<=0)$('toast').classList.remove('show')}
  if(++frame%2===0)hud();
  if(frame%20===0)$('focusTip').classList.toggle('hidden',COARSE||screen==='game'||screen==='loading'||document.hasFocus());
  renderer.render(scene,camera)}
// boot
resize();applyQuality();spawn(new V(0,H(0,2)+0.4,2),0,0);body.visible=false;
requestAnimationFrame(()=>{$('loading').classList.add('hidden');showScreen('title');requestAnimationFrame(loop)});
document.addEventListener('visibilitychange',()=>{if(document.hidden&&screen==='game')openPause()});
addEventListener('keydown',e=>{if(e.isTrusted&&screen==='game'&&(e.code==='Escape'||e.code==='KeyP'))openPause()});
document.addEventListener('pointerlockchange',()=>{if(!locked()&&screen==='game'&&!plFail&&!COARSE&&!dragging)openPause()});
