/* ================= input ================= */
let screen='loading';
const keys=Object.create(null);let lastDev=COARSE?'touch':'kbm';
let mouseL=false,mouseR=false,mdx=0,mdy=0,dragging=false,plFail=false;
const touchHeld={drop:false,leap:false,use:false};let touchLeap=false,touchUse=false,touchThrow=false;const stick={x:0,y:0};let lookDX=0,lookDY=0;
const trusted=e=>{if(!e.isTrusted){AUDIT.untrusted++;return false}AUDIT.trusted++;return true};
const PRESS=[];
addEventListener('keydown',e=>{if(!trusted(e))return;if(['Space','ArrowUp','ArrowDown','ArrowLeft','ArrowRight','Tab'].includes(e.code))e.preventDefault();
  lastDev='kbm';if(!keys[e.code]){keys[e.code]=true;PRESS.push(e.code)}});
addEventListener('keyup',e=>{if(!e.isTrusted)return;keys[e.code]=false});
addEventListener('blur',()=>{for(const k in keys)keys[k]=false;mouseL=mouseR=false;if(screen==='game')openPause()});
document.addEventListener('pointerlockerror',()=>{plFail=true});
const locked=()=>document.pointerLockElement===canvas;
function tryLock(){if(COARSE||plFail||locked())return;try{const r=canvas.requestPointerLock();if(r&&r.catch)r.catch(()=>{plFail=true})}catch(e){plFail=true}}
canvas.addEventListener('mousedown',e=>{if(!trusted(e))return;lastDev='kbm';AU.init();if(screen!=='game')return;
  if(locked()){if(e.button===0){mouseL=true;PRESS.push('MouseL')}if(e.button===2){mouseR=true;PRESS.push('MouseR')}}else{tryLock();dragging=true}});
addEventListener('mouseup',e=>{if(!e.isTrusted)return;if(e.button===0)mouseL=false;if(e.button===2)mouseR=false;dragging=false});
canvas.addEventListener('contextmenu',e=>e.preventDefault());
addEventListener('mousemove',e=>{if(!e.isTrusted)return;if(locked()||dragging){mdx+=e.movementX;mdy+=e.movementY}});
if(COARSE)document.body.classList.add('touch');
let stickId=null,stickO={x:0,y:0},lookId=null,lookL={x:0,y:0};
const sBase=$('stickBase'),sKnob=$('stickKnob');
const ICON={hand:'<svg viewBox="0 0 24 24"><path d="M12 2a1.5 1.5 0 0 1 1.5 1.5V11h.5V4.5a1.5 1.5 0 0 1 3 0V12h.5V7.5a1.5 1.5 0 0 1 3 0V15a7 7 0 0 1-7 7h-1a7 7 0 0 1-6.3-4l-2.4-5a1.5 1.5 0 0 1 2.6-1.4L8 14V5.5a1.5 1.5 0 0 1 3 0V11h.5V3.5A1.5 1.5 0 0 1 12 2z"/></svg>',
  foot:'<svg viewBox="0 0 24 24"><path d="M9 9c3 0 5 3 5 7s-1.6 6-4.5 6S5 20 5 16.5 6 9 9 9zm6.5-5a1.6 1.6 0 1 1 0 3.2 1.6 1.6 0 0 1 0-3.2zM12 2.2a1.8 1.8 0 1 1 0 3.6 1.8 1.8 0 0 1 0-3.6zm6.6 4.4a1.3 1.3 0 1 1 0 2.6 1.3 1.3 0 0 1 0-2.6zm1 3.6a1.1 1.1 0 1 1 0 2.2 1.1 1.1 0 0 1 0-2.2zM8.2 3.6a1.9 1.9 0 1 1 0 3.8 1.9 1.9 0 0 1 0-3.8z"/></svg>'};
[['tLH','hand','L'],['tRH','hand','R'],['tLF','foot','L'],['tRF','foot','R']].forEach(([id,ic,s])=>{$(id).innerHTML=ICON[ic]+s});
const touchLimbTaps=[];
document.querySelectorAll('[data-limb]').forEach(b=>b.addEventListener('touchstart',e=>{e.preventDefault();e.stopPropagation();if(!trusted(e))return;lastDev='touch';AU.init();touchLimbTaps.push(+b.dataset.limb)},{passive:false}));
const hb=(id,on,off)=>{const el=$(id);el.addEventListener('touchstart',e=>{e.preventDefault();e.stopPropagation();if(!trusted(e))return;lastDev='touch';AU.init();el.classList.add('on');on()},{passive:false});
  el.addEventListener('touchend',e=>{e.preventDefault();el.classList.remove('on');off&&off()},{passive:false});el.addEventListener('touchcancel',()=>{el.classList.remove('on');off&&off()})};
hb('tAll',()=>{const on=P.tog.every(x=>x);for(let i=0;i<4;i++){P.tog[i]=!on;if(on){P.grips[i]=null;P.latch[i]=false}}});hb('tDrop',()=>{touchHeld.drop=true},()=>{touchHeld.drop=false});
hb('tLeap',()=>{touchLeap=true;touchHeld.leap=true},()=>{touchHeld.leap=false});hb('tUse',()=>{touchUse=true;touchHeld.use=true},()=>{touchHeld.use=false});hb('tThrow',()=>{touchThrow=true});
$('pauseBtn').addEventListener('click',e=>{if(e.isTrusted&&screen==='game')openPause()});
$('pauseBtn').addEventListener('touchstart',e=>{e.preventDefault();if(trusted(e)&&screen==='game')openPause()},{passive:false});
function moveKnob(x,y){let dx=x-stickO.x,dy=y-stickO.y;const m=Math.hypot(dx,dy),R0=56;if(m>R0){dx*=R0/m;dy*=R0/m}stick.x=dx/R0;stick.y=-dy/R0;sKnob.style.left=(stickO.x+dx-27)+'px';sKnob.style.top=(stickO.y+dy-27)+'px'}
canvas.addEventListener('touchstart',e=>{e.preventDefault();if(!trusted(e))return;lastDev='touch';AU.init();for(const t of e.changedTouches){
  if(t.clientX<innerWidth*0.42&&stickId===null){stickId=t.identifier;stickO={x:t.clientX,y:t.clientY};sBase.style.display=sKnob.style.display='block';sBase.style.left=(t.clientX-62)+'px';sBase.style.top=(t.clientY-62)+'px';$('stickHint').style.opacity=0;moveKnob(t.clientX,t.clientY)}
  else if(lookId===null){lookId=t.identifier;lookL={x:t.clientX,y:t.clientY}}}},{passive:false});
canvas.addEventListener('touchmove',e=>{e.preventDefault();if(!e.isTrusted)return;for(const t of e.changedTouches){if(t.identifier===stickId)moveKnob(t.clientX,t.clientY);else if(t.identifier===lookId){lookDX+=t.clientX-lookL.x;lookDY+=t.clientY-lookL.y;lookL={x:t.clientX,y:t.clientY}}}},{passive:false});
const tEnd=e=>{for(const t of e.changedTouches){if(t.identifier===stickId){stickId=null;stick.x=stick.y=0;sBase.style.display=sKnob.style.display='none';$('stickHint').style.opacity=1}if(t.identifier===lookId)lookId=null}};
canvas.addEventListener('touchend',tEnd);canvas.addEventListener('touchcancel',tEnd);
let gpPrev=[],gpAxPrev={x:0,y:0},gpName='',gpRepeat=0;
function readPad(){let pads=[];try{pads=navigator.getGamepads?navigator.getGamepads():[]}catch(e){}for(const p of pads)if(p&&p.connected)return p;return null}
const dz=v=>Math.abs(v)<0.16?0:Math.sign(v)*((Math.abs(v)-0.16)/0.84);
const IN={lx:0,ly:0,hold:[false,false,false,false],src:[0,0,0,0],jump:false,jumpHeld:false,release:false,sprint:false,brach:false,rollIn:0,level:false,use:false,useHeld:0,throw:false,yawD:0,pitD:0};
let gpSprint=false;
function gather(dt){
  IN.jump=false;IN.release=false;IN.level=false;IN.rollIn=0;IN.use=false;IN.throw=false;
  let mx=(keys.KeyD?1:0)-(keys.KeyA?1:0),my=(keys.KeyW?1:0)-(keys.KeyS?1:0);
  const lx=(keys.ArrowRight?1:0)-(keys.ArrowLeft?1:0),ly=(keys.ArrowUp?1:0)-(keys.ArrowDown?1:0);
  const ex=[keys.KeyQ||mouseL,keys.KeyE||mouseR,!!keys.KeyZ,!!keys.KeyC];let all=!!keys.KeyF;
  const pressedEdge=[false,false,false,false];let allEdge=false;
  for(const k of PRESS){if(k==='KeyQ'||k==='MouseL')pressedEdge[0]=true;if(k==='KeyE'||k==='MouseR')pressedEdge[1]=true;if(k==='KeyZ')pressedEdge[2]=true;if(k==='KeyC')pressedEdge[3]=true;if(k==='KeyF')allEdge=true;
    if(k==='Space')IN.jump=true;if(k==='KeyR')IN.use=true;if(k==='KeyT')IN.throw=true;if(k==='Minus')bumpFov(-5);if(k==='Equal')bumpFov(5);if(k==='KeyV')cycleReadout()}
  for(const i of touchLimbTaps){pressedEdge[i]=true}
  if(keys.KeyX)IN.release=true;IN.sprint=!!(keys.ShiftLeft||keys.ShiftRight);IN.brach=IN.sprint;   // hand-over-hand along a branch: Shift / L3 only (never a full stick push)IN.jumpHeld=!!keys.Space||touchHeld.leap;
  let useDown=!!keys.KeyR||touchHeld.use;
  IN.rollIn=(keys.BracketRight?1:0)-(keys.BracketLeft?1:0);
  if(touchLeap){IN.jump=true;touchLeap=false}if(touchHeld.drop)IN.release=true;if(touchUse){IN.use=true;touchUse=false}if(touchThrow){IN.throw=true;touchThrow=false}
  mx+=stick.x;my+=stick.y;if(Math.hypot(stick.x,stick.y)>0.97)IN.sprint=true;
  let yawD=-(mdx*0.0022+lookDX*0.0055)*S.sens,pitD=-(mdy*0.0022+lookDY*0.0055)*S.sens*(S.inv?-1:1);mdx=mdy=lookDX=lookDY=0;
  yawD-=lx*2.3*dt*S.sens;pitD+=ly*1.9*dt*S.sens;
  const gp=readPad();
  if(gp){gpName=gp.id;const b=i=>!!(gp.buttons[i]&&(gp.buttons[i].pressed||gp.buttons[i].value>0.35)),ed=i=>b(i)&&!gpPrev[i];
    const ax=dz(gp.axes[0]||0),ay=dz(gp.axes[1]||0),rx=dz(gp.axes[2]||0),ry=dz(gp.axes[3]||0);
    if(ax||ay||rx||ry||gp.buttons.some(x=>x&&x.pressed))lastDev='pad';
    mx+=ax;my-=ay;const cv=v=>Math.sign(v)*Math.pow(Math.abs(v),1.6);yawD-=cv(rx)*3.1*dt*S.sens;pitD-=cv(ry)*2.4*dt*S.sens*(S.inv?-1:1);
    ex[0]=ex[0]||b(4);ex[1]=ex[1]||b(5);ex[2]=ex[2]||b(6);ex[3]=ex[3]||b(7);all=all||b(2);
    [4,5,6,7].forEach((bi,i)=>{if(ed(bi))pressedEdge[i]=true});if(ed(2))allEdge=true;
    if(ed(0))IN.jump=true;if(b(0))IN.jumpHeld=true;if(b(1))IN.release=true;if(ed(10))gpSprint=!gpSprint;if(gpSprint){IN.sprint=true;IN.brach=true}if(Math.hypot(ax,ay)<0.2)gpSprint=false;
    if(ed(11))IN.level=true;if(ed(3))IN.use=true;if(b(3))useDown=true;if(ed(13))IN.throw=true;IN.rollIn+=(b(15)?1:0)-(b(14)?1:0);if(ed(9))openPause();if(ed(8))cycleReadout();
    gpPrev=gp.buttons.map((_,i)=>b(i))}
  IN.useHeld=useDown?IN.useHeld+dt:0;
  const m=Math.hypot(mx,my);if(m>1){mx/=m;my/=m}IN.lx=mx;IN.ly=my;
  // hands that hold food: the hand button drops it; otherwise a press may pick something up
  for(let i=0;i<2;i++){if(!ex[i]&&!(i===0?touchLimbTaps.includes(0):touchLimbTaps.includes(1)))P.handLock[i]=false;
    if(pressedEdge[i]){if(P.held[i]){releaseItem(i,false);pressedEdge[i]=false;P.tog[i]=false;continue}
      const ic=itemCand[i];if(ic&&(!P.cand[i]||ic.score<1.4)){pickUp(i,ic);P.handLock[i]=true;P.tog[i]=false;pressedEdge[i]=false;continue}
      if(P.inWater&&P.headDepth>-0.1&&!P.cand[i]&&catchFish(i)){P.handLock[i]=true;pressedEdge[i]=false;continue}}}
  // grip resolution (hold or toggle; touch always toggles)
  const toggleMode=S.gripMode==='toggle';
  for(let i=0;i<4;i++){const tapped=touchLimbTaps.includes(i);if(pressedEdge[i]||allEdge){P.latch[i]=false;if(toggleMode||tapped){if(allEdge)P.tog[i]=true;else P.tog[i]=!P.tog[i];if(!P.tog[i]){P.grips[i]=null;P.limbCd[i]=0.2}}}}
  touchLimbTaps.length=0;
  for(let i=0;i<4;i++){const explicit=!toggleMode&&ex[i],viaAll=!toggleMode&&all;IN.hold[i]=explicit||viaAll||P.tog[i]||P.latch[i];IN.src[i]=explicit?1:0}
  if(IN.release||IN.jump){P.latch=[false,false,false,false];P.tog=[false,false,false,false]}
  if(IN.use){if(!useItem(P.held[1]?1:0)&&!P.held[0]&&!P.held[1])tryDrinkWater()}
  if(IN.throw){if(P.held[1])releaseItem(1,true);else if(P.held[0])releaseItem(0,true)}
  IN.yawD=yawD;IN.pitD=pitD;
  if(game.tut)game.tut.yawAcc+=Math.abs(yawD);
  PRESS.length=0}
