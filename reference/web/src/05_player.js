/* ================= monkey: rigid body (XPBD) ================= */
// body frame: +Y spine (hips->head), -Z chest/belly, +X right. Mass/inertia of a ~7 kg monkey.
const MASS=7,INV_M=1/MASS,IB=new V(0.24,0.075,0.24),INV_IB=new V(1/IB.x,1/IB.y,1/IB.z),G=9.81,H_STEP=1/240;
const COLL=[{o:new V(0,0.36,-0.03),r:0.11,vol:0.2,name:'head'},{o:new V(0,0.12,0),r:0.15,vol:0.45,name:'chest'},{o:new V(0,-0.19,0.01),r:0.14,vol:0.35,name:'hip'}];
const BODY_VOL=0.0072;   // m^3 -> mean density ~970 kg/m^3 with full lungs: floats, barely
const LIMBS=[{n:'LH',side:-1,arm:true,L:0.8,o:new V(-0.16,0.25,-0.02)},{n:'RH',side:1,arm:true,L:0.8,o:new V(0.16,0.25,-0.02)},
  {n:'LF',side:-1,arm:false,L:0.66,o:new V(-0.11,-0.24,0)},{n:'RF',side:1,arm:false,L:0.66,o:new V(0.11,-0.24,0)}];
const P={x:new V(),v:new V(),q:new Q(),w:new V(),xp:new V(),qp:new Q(),
  grips:[null,null,null,null],cand:[null,null,null,null],latch:[false,false,false,false],tog:[false,false,false,false],limbCd:[0,0,0,0],transit:[0,0,0,0],
  held:[null,null],handLock:[false,false],pending:[null,null,null,null],cooldown:0,leftT:0,leftSegs:[],ignoreSeg:null,ignoreT:0,
  gaze:new Q(),rel:new Q(),facing:0,quad:1,mode:'ground',grounded:false,onBranch:false,inWater:false,headDepth:-1,waterKind:'',
  stam:1,oxy:1,stamInf:true,slipT:0,downT:0,impact:0,airT:0,maxFall:0,phase:0,climbPhase:0,fov:78,landDip:0,manualRoll:0,
  lastEnd:new V(),lastQ:new Q(),relatch:[false,false,false,false],wet:0,hurtT:0,lastImpactKind:'',twRef:new V(0,0,1),swingAmp:0,swingE:0,pivot:new V(),eyePen:0};
// convenience aliases used by HUD / missions
Object.defineProperty(P,'pos',{get(){return P.x}});Object.defineProperty(P,'vel',{get(){return P.v}});
const _a=new V(),_b=new V(),_c=new V(),_e=new V(),_f=new V(),_g=new V(),_r=new V(),_n=new V(),_t=new V(),_qa=new Q(),_qb=new Q(),_m3=new THREE.Matrix4();
const up=new V(0,1,0);
// world <-> body helpers
const toWorld=(o,out)=>out.copy(o).applyQuaternion(P.q).add(P.x);
function invIw(vec,out){_qa.copy(P.q).invert();out.copy(vec).applyQuaternion(_qa);out.set(out.x*INV_IB.x,out.y*INV_IB.y,out.z*INV_IB.z);return out.applyQuaternion(P.q)}
function Iw(vec,out){_qa.copy(P.q).invert();out.copy(vec).applyQuaternion(_qa);out.set(out.x*IB.x,out.y*IB.y,out.z*IB.z);return out.applyQuaternion(P.q)}
function rotateBy(theta){ // q += 0.5*[theta,0]*q
  _qb.set(theta.x*0.5,theta.y*0.5,theta.z*0.5,0).multiply(P.q);P.q.set(P.q.x+_qb.x,P.q.y+_qb.y,P.q.z+_qb.z,P.q.w+_qb.w).normalize()}
let corr=0,vdt=0;
// XPBD positional correction: move body point pw along unit n by c (static partner)
// rs < 1: the force acts through a joint whose muscles take part of the torque (shoulder/hip), so it turns the torso less
function pbd(pw,n,c,alpha,h,rs=1){_r.subVectors(pw,P.x);_a.crossVectors(_r,n);invIw(_a,_b);const w=INV_M+rs*_a.dot(_b);const dl=c/(w+alpha/(h*h));
  P.x.addScaledVector(n,dl*INV_M);corr+=Math.abs(dl*INV_M);_c.copy(n).multiplyScalar(dl*rs);_a.crossVectors(_r,_c);invIw(_a,_b);rotateBy(_b);return dl}
function applyForceAt(F,pw,h){P.v.addScaledVector(F,h*INV_M);_r.subVectors(pw,P.x);_a.crossVectors(_r,F);invIw(_a,_b);P.w.addScaledVector(_b,h)}
function applyImpulseAt(J,pw){P.v.addScaledVector(J,INV_M);_r.subVectors(pw,P.x);_a.crossVectors(_r,J);invIw(_a,_b);P.w.add(_b)}
function pdTorque(qT,kp,kd,h,scale=1,maxErr=9){ // critically-damped orientation servo, torque through the inertia
  _qa.copy(qT).multiply(_qb.copy(P.q).invert());if(_qa.w<0){_qa.x=-_qa.x;_qa.y=-_qa.y;_qa.z=-_qa.z;_qa.w=-_qa.w}
  const s=Math.sqrt(1-Math.min(1,_qa.w*_qa.w)),ang=2*Math.acos(clamp(_qa.w,-1,1));_e.set(0,0,0);if(s>1e-5)_e.set(_qa.x/s,_qa.y/s,_qa.z/s).multiplyScalar(Math.min(ang,maxErr));
  _e.multiplyScalar(kp).addScaledVector(P.w,-kd).multiplyScalar(scale);P.w.addScaledVector(_e,h)} // (unit-inertia servo: acts as angular acceleration)
function basisQ(bx,by,bz,out){_m3.makeBasis(bx,by,bz);return out.setFromRotationMatrix(_m3)}

/* ----- geometry helpers ----- */
const segT=(p,s)=>clamp(((p.x-s.a.x)*s.ab.x+(p.y-s.a.y)*s.ab.y+(p.z-s.a.z)*s.ab.z)/s.len2,0,1);
const segPt=(s,t,o)=>o.copy(s.ab).multiplyScalar(t).add(s.a);
const _rr=new V();
function raySegT(p1,d1,s){const d2=s.ab;_rr.subVectors(p1,s.a);const a=d1.dot(d1),e=s.len2,f=d2.dot(_rr),c=d1.dot(_rr),b=d1.dot(d2),den=a*e-b*b;
  const S1=den>1e-8?clamp((b*f-c*e)/den,0,1):0;return clamp((b*S1+f)/e,0,1)}
const _ax=new V(),_nn=new V();
function anchorOf(g,root,o){if(g.type==='surf')return o.copy(g.p);segPt(g.seg,g.t,_ax);_nn.subVectors(root,_ax);_nn.addScaledVector(g.seg.ab,-_nn.dot(g.seg.ab)/g.seg.len2);const l=_nn.length()||1;return o.copy(_ax).addScaledVector(_nn,g.seg.r*0.9/l)}
function gripNormal(g,root,o){if(g.type==='surf')return o.copy(g.n);segPt(g.seg,g.t,_ax);o.subVectors(root,_ax);o.addScaledVector(g.seg.ab,-o.dot(g.seg.ab)/g.seg.len2);return o.normalize()}
// closest point on the terrain surface (Newton projection onto y=H(x,z))
function terrainClosest(p,o){o.copy(p);for(let k=0;k<4;k++){const h=H(o.x,o.z);Hn(o.x,o.z,_nn);const f=(o.y-h)*_nn.y;o.addScaledVector(_nn,-f)}o.y=H(o.x,o.z);return o}
const nGrips=()=>(P.grips[0]?1:0)+(P.grips[1]?1:0)+(P.grips[2]?1:0)+(P.grips[3]?1:0);
const limbRoot=(i,out)=>toWorld(LIMBS[i].o,out);
const _kAP=[new V(),new V(),new V(),new V()],_kr2=new V(),_kvt=new V(),_khd=new V(),_krt=new V(),_kdd=new V(),_kdt=new V(),_kpe=new V(),_ksp=new V(),_khc=new V(),_kfc=new V(),_kpb=new V(),_kpa=new V(),_kvv=new V(),_kvo=new V(),_kba=new V(),_ksm=new V(),_keu2=new THREE.Euler(0,0,0,'YXZ');
// horizontal direction the camera faces (yaw only), well defined even when looking straight up
function heading(o){_keu2.setFromQuaternion(P.gaze,'YXZ');return o.set(-Math.sin(_keu2.y),0,-Math.cos(_keu2.y))}
// centroid of the grip anchors of limbs lo..hi-1; returns how many
function gripCentroid(lo,hi,o){let k=0;o.set(0,0,0);for(let i=lo;i<hi;i++){const g=P.grips[i];if(!g)continue;limbRoot(i,_root);anchorOf(g,_root,_pt);o.add(_pt);k++}if(k)o.divideScalar(k);return k}
// horizontal axis of the bar/branch the hands hold (not a vine or trunk); false if none
function barAxis(o){for(let i=0;i<2;i++){const g=P.grips[i];if(g&&g.type==='seg'&&g.seg.kind!=='vine'&&!g.seg.vert){o.copy(g.seg.ab).setY(0);if(o.lengthSq()<1e-4)return false;o.normalize();return true}}return false}
// pendulum pivot: the top of a held vine (rope), otherwise the grip point(s)
function swingPivot(o){for(let i=0;i<4;i++){const g=P.grips[i];if(g&&g.type==='seg'&&g.seg.kind==='vine')return o.copy(g.seg.top)}gripCentroid(0,4,o);return o}
// body posture while holding: spine along `spine`, back toward `back` (projected). When the two are nearly parallel (e.g. looking
// straight up a vine) the last good twist is kept, so the body never whips round chasing an undefined direction.
function holdPosture(spine,back,kp,h){_kpb.copy(back).addScaledVector(spine,-back.dot(spine));
  if(_kpb.lengthSq()>0.12)P.twRef.copy(_kpb.normalize());
  _kpb.copy(P.twRef).addScaledVector(spine,-P.twRef.dot(spine));if(_kpb.lengthSq()<1e-4){_kpb.set(0,0,1).applyQuaternion(P.q);_kpb.addScaledVector(spine,-_kpb.dot(spine))}_kpb.normalize();P.twRef.copy(_kpb);
  _kpa.crossVectors(spine,_kpb);basisQ(_kpa,spine,_kpb,_qT);pdTorque(_qT,kp,10,h,1,1.0)}
// a held vine hangs from its top straight toward the limbs holding it (taut rope); its swing rate is kept for when it is let go
function ropeUpdate(h){for(let i=0;i<4;i++){const g=P.grips[i];if(!g||g.type!=='seg'||g.seg.kind!=='vine')continue;const s=g.seg;if(s.rk!==AUDIT.steps){s.rk=AUDIT.steps;s.rp=s.rp||new V();s.rp.set(0,0,0);s.rn=0}limbRoot(i,_root);s.rp.add(_root);s.rn++}
  for(let i=0;i<4;i++){const g=P.grips[i];if(!g||g.type!=='seg'||g.seg.kind!=='vine')continue;const s=g.seg;if(!s.rn)continue;
    _kvv.copy(s.rp).divideScalar(s.rn).sub(s.top);const D=_kvv.length();if(D>0.05){_kvv.divideScalar(D);_kvo.copy(s.dir);setVineDir(s,_kvv);s.dw.subVectors(_kvv,_kvo).divideScalar(h)}s.held=true;s.rn=0}}
/* ----- grab search: segments (trees, palms, vines, stems), boulders, steep rock ----- */
const head=new V(),camF=new V(),camR=new V(),camU=new V(),_root=new V(),_pt=new V(),_tmp=new V(),_ray=new V(),_bl=[];
function findGrab(i,assist,near){const l=LIMBS[i];limbRoot(i,_root);const reach=l.L+(assist&&S.assist?0.34:0.14);let best=null,bs=1e9;const src=near||_root;_ray.copy(camF).multiplyScalar(2.2);
  if(l.arm&&P.held[i])return null;
  const ang=p=>{_tmp.subVectors(p,head);const L=_tmp.length()||1;return Math.acos(clamp(_tmp.dot(camF)/L,-1,1))};
  const holding=P.grips.filter(Boolean).map(g=>g.seg);
  const leaping=P.leapT>0&&P.v.lengthSq()>4;
  // hanging from one horizontal branch by both hands: the feet swing up to that same branch
  const hangBar=!l.arm&&!near&&P.grips[0]&&P.grips[1]&&P.grips[0].seg&&P.grips[0].seg===P.grips[1].seg&&!P.grips[0].seg.vert&&!P.grips[2]&&!P.grips[3]?P.grips[0].seg:null;if(leaping)_vd.copy(P.v).normalize();
  for(const s of query(_root,reach+2.5)){if(P.leftT>0&&P.leftSegs.includes(s))continue;const handSeg=!l.arm&&((P.grips[0]&&P.grips[0].seg===s)||(P.grips[1]&&P.grips[1].seg===s));
    const same=(!near&&l.arm&&holding.includes(s)?0.45:0)-(P.mode==='air'&&l.arm&&!s.vert?0.22:0)+(P.mode==='air'&&l.arm&&(s.kind==='trunk'||s.kind==='palm')?0.3:0)-(handSeg&&!near?1.0:0);   // feet hook over the branch the hands hang from   // mid-air, hands reach for horizontal branches
   
    let t=segT(src,s);segPt(s,t,_pt);let d=_root.distanceTo(_pt)-s.r;
    if(leaping&&_tmp.subVectors(_pt,P.x).dot(_vd)<0.5)continue;   // just after a leap, hands only reach for what lies ahead along the flight
    if(hangBar&&s!==hangBar)continue;
    const stub=(t<0.03&&!s.prev)||(t>0.97&&!s.next)?0.12:0;   // a dead end of a branch: prefer the branch it joins
    if(d<reach){const sc=(l.arm&&!near?d+0.5*ang(_pt):d-0.3*(_root.y-_pt.y))+(near?_pt.distanceTo(near)*1.5:0)+same+stub;if(sc<bs){bs=sc;best={type:'seg',seg:s,t}}}
    if(l.arm&&!near){t=raySegT(head,_ray,s);segPt(s,t,_pt);d=_root.distanceTo(_pt)-s.r;if(d<reach){const sc=0.3*d+0.9*ang(_pt)-0.25+same;if(sc<bs){bs=sc;best={type:'seg',seg:s,t}}}}}
  for(const b of boulderNear(_root,reach+0.5,_bl)){_t.subVectors(src,b.c).normalize();_pt.copy(b.c).addScaledVector(_t,boulderRad(b,_t)*0.995);boulderSD(b,_pt,_t);const d=_root.distanceTo(_pt);
    if(d<reach&&_t.y<0.92){const sc=(l.arm&&!near?d+0.5*ang(_pt):d)+(near?_pt.distanceTo(near)*1.5:0)+0.05;if(sc<bs){bs=sc;best={type:'surf',p:_pt.clone(),n:_t.clone(),kind:'rock'}}}}
  // steep terrain / cliff faces are climbable rock
  terrainClosest(src,_pt);Hn(_pt.x,_pt.z,_n);if(_n.y<0.7){const d=_root.distanceTo(_pt);if(d<reach){const sc=(l.arm&&!near?d+0.5*ang(_pt):d)+(near?_pt.distanceTo(near)*1.5:0)+0.08;if(sc<bs){bs=sc;best={type:'surf',p:_pt.clone(),n:_n.clone(),kind:'cliff'}}}}
  return hangBar&&best&&best.seg!==hangBar?null:best}

/* ----- ground support probe (terrain, branch tops, boulder tops) ----- */
const GP={y:-1e9,n:new V(0,1,0),kind:'',seg:null};
function groundProbe(p){GP.y=H(p.x,p.z);Hn(p.x,p.z,GP.n);GP.kind='terrain';GP.seg=null;
  for(const s of query(p,1.2)){if(s.vert||s.kind==='vine'||(s===P.ignoreSeg&&P.ignoreT>0))continue;const t=segT(p,s);segPt(s,t,_pt);const dx=p.x-_pt.x,dz=p.z-_pt.z,dh=Math.hypot(dx,dz);
    if(dh<s.cr+0.06&&_pt.y<p.y+0.05){const top=_pt.y+Math.sqrt(Math.max(0,(s.cr+0.06)**2-dh*dh));if(top>GP.y){GP.y=top;GP.n.set(0,1,0);GP.kind='branch';GP.seg=s}}}
  for(const b of boulderNear(p,0.2,_bl)){const top=boulderTop(b,p.x,p.z);if(top>GP.y&&top<p.y+0.1){GP.y=top;_pt.set(p.x,top,p.z);boulderSD(b,_pt,GP.n);GP.kind='rock';GP.seg=null}}
  return GP}

/* ----- spawn ----- */
function spawn(pos,yaw,pitch,grips){P.x.copy(pos);P.v.set(0,0,0);P.w.set(0,0,0);P.facing=yaw;
  const quad=!grips;P.quad=quad?1:0;
  // body orientation: quadruped stance on the ground, upright when hanging
  if(quad){_a.set(-Math.sin(yaw),0.25,-Math.cos(yaw)).normalize();_b.set(0,1,0).addScaledVector(_a,-_a.y).normalize();_c.crossVectors(_a,_b);basisQ(_c,_a,_b,P.q)}
  else P.q.setFromEuler(new THREE.Euler(0,yaw,0,'YXZ'));
  P.gaze.setFromEuler(new THREE.Euler(pitch||0,yaw,0,'YXZ'));
  P.rel.copy(neckFrame(_nf).invert().multiply(P.gaze));
  P.grips=[null,null,null,null];P.latch=[false,false,false,false];P.tog=[false,false,false,false];P.cooldown=0.15;P.limbCd=[0,0,0,0];P.transit=[0,0,0,0];
  if(grips)grips.forEach(([i,seg,t])=>{P.grips[i]={type:'seg',seg,t};P.latch[i]=true});
  P.slipT=0;P.downT=0;P.airT=0;P.maxFall=0;P.impact=0;P.oxy=1;P.mode=quad?'ground':'swing';P.ignoreT=0;P.leftT=0;
  LIMBS.forEach(l=>l.init=false);P.lastEnd.copy(P.x);P.lastQ.copy(P.q);AUDIT.spawns++;ev('spawn',{x:+pos.x.toFixed(2),y:+pos.y.toFixed(2),z:+pos.z.toFixed(2)})}

/* ----- neck: head frame = torso * posture baseline * relative head rotation (limited) ----- */
function neckBase(o){return o.setFromAxisAngle(_n.set(1,0,0),P.quad*83*D2R*(1-0.85*(P.rear||0)))}
function neckFrame(o){neckBase(_qb);return o.copy(P.q).multiply(_qb)}
const _vd=new V(),_jp=new V(),_je=new V();const _eu=new THREE.Euler(0,0,0,'YXZ'),_nf=new Q(),_gc=new Q();
function updateGaze(yawD,pitD,rollD,level,dt){
  neckFrame(_nf);
  _gc.copy(_nf).multiply(P.rel);                        // where the head goes if the neck stays rigid
  // body rotation since last frame = gc * gaze^-1; split into a turn about vertical (twist) and a tilt (swing).
  // turning is fully cancelled by eyes+neck; tilt is cancelled by the stabilisation fraction. Neck limits (below) decide the rest.
  _qa.copy(_gc).multiply(_qb.copy(P.gaze).invert());if(_qa.w<0){_qa.x=-_qa.x;_qa.y=-_qa.y;_qa.z=-_qa.z;_qa.w=-_qa.w}
  _qb.set(0,_qa.y,0,_qa.w).normalize();_qa.multiply(_qb.invert());_qb.identity().slerp(_qa,1-S.stab);P.gaze.premultiply(_qb).normalize();
  _a.set(0,1,0).applyQuaternion(_nf);_qa.setFromAxisAngle(_a,yawD);P.gaze.premultiply(_qa);
  _qa.setFromAxisAngle(_b.set(1,0,0),pitD);P.gaze.multiply(_qa);
  // righting reflex: eyes roll toward a level horizon (the neck limit below decides how far that can go)
  _a.set(0,0,-1).applyQuaternion(P.gaze);_b.set(1,0,0).applyQuaternion(P.gaze);_c.crossVectors(_a,up);
  if(_c.lengthSq()>0.02&&!level){_c.normalize();const ang=Math.atan2(_e.crossVectors(_b,_c).dot(_a),_b.dot(_c));_qa.setFromAxisAngle(_a,ang*Math.min(1,dt*5));P.gaze.premultiply(_qa)}
  // neck limits relative to the torso
  _qa.copy(_nf).invert().multiply(P.gaze);_eu.setFromQuaternion(_qa,'YXZ');
  _eu.y=clamp(_eu.y,-1.75,1.75);_eu.x=clamp(_eu.x,-1.35,1.35);_eu.z=clamp(_eu.z+rollD,-0.6,0.6);if(level)_eu.z*=Math.exp(-dt*8);
  P.rel.setFromEuler(_eu);P.gaze.copy(_nf).multiply(P.rel).normalize();
  camF.set(0,0,-1).applyQuaternion(P.gaze);camR.set(1,0,0).applyQuaternion(P.gaze);camU.set(0,1,0).applyQuaternion(P.gaze);
  return _eu}
/* ----- 3D-relative movement direction on a manifold with normal n ----- */
function moveOnPlane(n,lx,ly,out,preferUp){_a.copy(camF).addScaledVector(n,-camF.dot(n));_b.copy(camU).addScaledVector(n,-camU.dot(n));
  const into=Math.abs(camF.dot(n));const k=preferUp?smooth(0.3,0.75,into):smooth(0.82,0.97,into);
  if(_a.lengthSq()>1e-6)_a.normalize();if(_b.lengthSq()>1e-6)_b.normalize();_c.copy(_a).multiplyScalar(1-k).addScaledVector(_b,k*(camF.dot(n)<0||preferUp?1:-1));if(_c.lengthSq()>1e-6)_c.normalize();
  _e.copy(camR).addScaledVector(n,-camR.dot(n));if(_e.lengthSq()>1e-6)_e.normalize();
  return out.copy(_c).multiplyScalar(ly).addScaledVector(_e,lx)}

/* ================= the step ================= */
const _mv=new V(),_cur=new V(),_wv=new V(),_cw=new V(),_vr=new V(),_qT=new Q(),contacts=[];const _wiC=[{},{},{}].map(()=>({y:-1e9,kind:'',cur:new V(),fresh:true}));
let frameWater=null;
function step(h){
  AUDIT.steps++;
  if(P.x.distanceTo(P.lastEnd)>1e-6){AUDIT.teleports++;ev('audit_teleport')}
  P.xp.copy(P.x);P.qp.copy(P.q);corr=0;vdt=0;contacts.length=0;
  P.cooldown-=h;P.leapT=(P.leapT||0)-h;P.ignoreT-=h;P.leftT-=h;P.slipT-=h;P.hurtT-=h;for(let i=0;i<4;i++){P.limbCd[i]-=h;P.transit[i]-=h}
  // --- grips from input ---
  for(let i=0;i<4;i++){
    if(i<2&&P.held[i]){P.grips[i]=null;continue}
    if(!IN.hold[i])P.relatch[i]=false;   // after topping out, a held grab button must be pressed again before it grabs
    if(!IN.hold[i]||IN.release){if(P.grips[i]){P.grips[i]=null;AU.release();ev('release',{limb:i})}continue}
    if(!P.grips[i]&&!P.relatch[i]&&!(P.pending&&P.pending[i])&&P.cooldown<=0&&P.limbCd[i]<=0&&P.transit[i]<=0&&!(i<2&&P.handLock[i])){const g=findGrab(i,true);if(g){P.grips[i]=g;AU.grip(g.seg?g.seg.kind:g.kind,0.5+P.v.length()*0.15);rumble(0.25,0.5,60);ev('grab',{limb:i,kind:g.seg?g.seg.kind:g.kind,seg:g.seg?(g.seg.name||g.seg.id):g.kind})}}}
  if(P.pending)for(let i=0;i<4;i++){const ng=P.pending[i];if(ng&&P.transit[i]<=0){if(IN.hold[i]&&!P.grips[i]&&!P.relatch[i]){P.grips[i]=ng;AU.grip(ng.kind||'rock',0.35)}P.pending[i]=null}}
  // grip failure from exhaustion (survival)
  if(!P.stamInf&&P.stam<=0){for(let i=0;i<4;i++)if(P.grips[i]&&Math.random()<h*1.5){P.grips[i]=null;P.limbCd[i]=1.2;ev('grip_fail',{limb:i})}}
  if(IN.release)P.cooldown=0.3;
  let n=nGrips();
  // --- water state at the three body spheres ---
  let sub=0;for(let k=0;k<3;k++){toWorld(COLL[k].o,_cw);const wi=waterInfo(_cw.x,_cw.z,_wiC[k]);const top=wi.y,d=top-(_cw.y-COLL[k].r);COLL[k].sub=clamp(d/(2*COLL[k].r),0,1);COLL[k].wy=top;sub+=COLL[k].sub*COLL[k].vol}
  toWorld(COLL[0].o,_cw);P.headDepth=_wiC[0].y-(_cw.y+0.04);P.inWater=sub>0.3;P.waterKind=_wiC[1].kind;_cur.copy(_wiC[1].cur);
  // --- jump / leap / pull-up / stroke ---
  if(IN.jump){
    if(n>0){const g0=P.grips.find(Boolean);const pull=g0.seg&&!g0.seg.vert&&camF.y>0.8&&P.grips[0]&&P.grips[1]&&P.grips[0].seg===P.grips[1].seg;
      P.leftSegs=P.grips.filter(Boolean).map(g=>g.seg).filter(Boolean);P.leftT=pull?0:0.6;P.grips=[null,null,null,null];P.cooldown=pull?0.3:0.06;P.leapT=pull?0:0.35;n=0;   // launch branches are excluded via leftSegs, so a fast leap can still catch a near target
      if(pull){P.v.set(0,5.2,0).addScaledVector(camF.clone().setY(0).normalize(),0.6);P.ignoreSeg=g0.seg;P.ignoreT=0.42;ev('pullup')}
      else{const vf=Math.max(0,P.v.dot(camF)),push=clamp(5.2-0.55*vf,2.2,5.2);   // force-velocity: arms add less when the body already swings that way
        P.v.multiplyScalar(0.8).addScaledVector(camF,push).addScaledVector(up,1.6);P.w.multiplyScalar(0.5);ev('leap');rumble(0,0.35,80);if(P.v.length()>6&&Math.random()<0.35)AU.call()}AU.leap()}
    else if(P.inWater){P.v.y=Math.max(P.v.y,2.6);P.v.addScaledVector(camF.clone().setY(0),1.2);ev('stroke')}
    else if(P.mode==='ground'){P.v.y=4.7*(P.stamInf||P.stam>0.1?1:0.6);_a.set(-Math.sin(P.facing),0,-Math.cos(P.facing));P.v.addScaledVector(_a,IN.ly*1.3);ev('jump');AU.hup();P.stam-=0.04}
    else if(P.mode==='down'){P.downT=Math.min(P.downT,0.1)}}
  // --- hold classification: deterministic, from which limbs hold what, and where ---
  //   climb   : braced on a rigid surface (trunk, palm, stem, rock, cliff) with 2+ limbs, or hands + feet wrapped round a vine (rope climb)
  //   swing   : hanging from ONE pivot by hands only or feet only - a pendulum (a bar, a branch, one hand on a trunk, or a vine rope from its top)
  //   suspend : slung under overhead holds that are spread apart (hands + feet on a branch, or hands on two branches) - held, not a pendulum
  let climbSeg=null,wall=0,vineH=0,vineF=0,hands=0,feet=0,ropeVine=null;
  for(let i=0;i<4;i++){const g=P.grips[i];if(!g)continue;if(i<2)hands++;else feet++;
    if(g.type==='surf')wall++;else if(g.seg.kind==='vine'){if(i<2)vineH++;else vineF++;ropeVine=g.seg}else if(g.seg.vert){wall++;if(!climbSeg)climbSeg=g.seg}}
  let hold='';
  if(n>0){if(wall>0&&n>=2)hold='climb';else if(vineH>0&&vineF>0){hold='climb';climbSeg=ropeVine}else if(hands>0&&feet>0)hold='suspend';
    else{let k=0;for(let i=0;i<4;i++){const g=P.grips[i];if(!g)continue;limbRoot(i,_root);anchorOf(g,_root,_kAP[k++])}let spread=0;
      for(let a=0;a<k;a++)for(let b=a+1;b<k;b++)spread=Math.max(spread,_kAP[a].distanceTo(_kAP[b]));
      // one vine is one rope = one pendulum, however far apart the hands are on it; two vines = slung between them
      if(vineH>0){const vs=P.grips.filter(g=>g&&g.seg&&g.seg.kind==='vine').map(g=>g.seg);spread=vs.some(v=>v!==vs[0])||vs.length<n?9:0}
      hold=spread<(P.mode==='suspend'?0.5:0.7)?'swing':'suspend'}}   // hysteresis: no flicker at the threshold
  // held vines are ropes: they hang from their top straight toward the hands that hold them
  ropeUpdate(h);
  toWorld(COLL[2].o,_a);const gp=groundProbe(_a.set(P.x.x,P.x.y,P.x.z));const above=P.x.y-gp.y;
  const canStand=gp.n.y>0.6&&above<(P.inWater?0.66:0.55)+0.3*(P.rear||0)&&P.v.y<3&&P.slipT<=0&&P.downT<=0;
  if(n>0)P.mode=hold;else if(P.inWater&&!(gp.n.y>0.6&&above<0.62&&P.headDepth<-0.05&&P.slipT<=0))P.mode='swim';else if(P.slipT>0||P.downT>0)P.mode='down';else if(canStand)P.mode='ground';else P.mode='air';
  P.hands=hands;P.feet=feet;
  if(P.mode!==P.lastMode){if(P.mode==='swing'||P.mode==='suspend'||P.mode==='climb')ev('hold',{mode:P.mode,hands,feet});P.lastMode=P.mode}
  P.grounded=P.mode==='ground';P.onBranch=P.grounded&&gp.kind==='branch';
  const mag=Math.min(1,Math.hypot(IN.lx,IN.ly));
  // --- forces ---
  _f.set(0,-G*MASS,0);
  // buoyancy + drag per sphere (submerged fraction), relative to the local current (surface water moves faster than deep water)
  if(sub>0){for(let k=0;k<3;k++){const c=COLL[k];if(c.sub<=0)continue;toWorld(c.o,_cw);_g.set(0,1000*G*BODY_VOL*c.vol*c.sub*(1.04),0);applyForceAt(_g,_cw,h);}
    const deep=clamp((P.headDepth-0.4)/1.6,0,1);_vr.copy(P.v).sub(_wv.copy(_cur).multiplyScalar(1-0.65*deep));
    const sp=_vr.length();_f.addScaledVector(_vr,-(0.5*1000*0.035*sp+9)*Math.min(1,sub*1.4));P.w.multiplyScalar(Math.exp(-6*h*sub))}
  else{_f.addScaledVector(P.v,-0.08*P.v.length())}   // air drag
  if(P.mode==='ground'){
    // virtual legs: spring-damper support + friction-limited drive along the ground
    // rearing up on the hind legs: standing still and looking up raises the shoulders to reach high food
    const rear=mag<0.15&&camF.y>0.42&&!P.onBranch;P.rear=(P.rear||0)+((rear?1:0)-(P.rear||0))*Math.min(1,h*4);
    const kL=MASS*160,cL=MASS*21,Fn=Math.max(0,kL*(0.36+0.26*P.rear-above)-cL*P.v.y+MASS*G*0.97);_f.y+=Fn;
    const slow=P.onBranch?0.45:1;moveOnPlane(gp.n,IN.lx,IN.ly,_mv,false);const spd=(IN.sprint&&(P.stamInf||P.stam>0.05)?7:3)*slow*(P.inWater?0.5:1);
    _g.copy(_mv).multiplyScalar(spd*mag).sub(_a.copy(P.v).addScaledVector(gp.n,-P.v.dot(gp.n)));const fric=(P.wet>0.5?0.8:1.2)*Fn;
    _g.multiplyScalar(MASS*12);if(_g.length()>fric)_g.setLength(fric);_f.add(_g);
    if(P.onBranch&&gp.seg&&mag<0.1){_d.copy(gp.seg.ab).normalize();_a.copy(P.v).addScaledVector(_d,-P.v.dot(_d));_f.addScaledVector(_a,-MASS*8)} // balance on branch
    // face where you look while moving, or when the neck is twisted far
    const gyaw=Math.atan2(-camF.x,-camF.z);let dy=((gyaw-P.facing+Math.PI*3)%TAU)-Math.PI;if(camF.y<-0.97||camF.y>0.97)dy=0;
    if(mag>0.1||Math.abs(dy)>1.1)P.facing+=dy*Math.min(1,h*(mag>0.1?6:2));
    _a.set(-Math.sin(P.facing),0,-Math.cos(P.facing));_a.addScaledVector(gp.n,-_a.dot(gp.n)).normalize();_a.addScaledVector(gp.n,0.22+3.2*P.rear).normalize();
    _b.copy(gp.n).addScaledVector(_a,-gp.n.dot(_a)).normalize();_c.crossVectors(_a,_b);basisQ(_c,_a,_b,_qT);pdTorque(_qT,140,24,h,1,0.6);
    P.phase+=h*(3+Math.hypot(P.v.x,P.v.z)*2.2);P.quad+=(1-P.quad)*Math.min(1,h*5)}
  else P.quad+=(0-P.quad)*Math.min(1,h*4);
  if(P.mode==='climb'){
    // limbs bear the load; muscles drive the body along the surface (3D-relative to where you look)
    _n.set(0,0,0);let k=0;for(let i=0;i<4;i++){const g=P.grips[i];if(!g)continue;limbRoot(i,_root);gripNormal(g,_root,_t);_n.add(_t);k++}_n.normalize();
    if(climbSeg){_d.copy(climbSeg.ab).normalize();if(_d.y<0)_d.negate()}else{_d.copy(up).addScaledVector(_n,-up.dot(_n)).normalize()}
    moveOnPlane(_n,IN.lx,IN.ly,_mv,true);const spd=(IN.sprint?2.4:1.5)*mag;
    // on a vine or rope the body swings round so that it faces where you look (the vine ends up in front of you)
    if(climbSeg&&climbSeg.r<0.08){_g.copy(camF).setY(0);if(_g.lengthSq()>0.05){_g.normalize().negate();_t.copy(_n).setY(0).normalize();const tang=_e.crossVectors(up,_t);const side=tang.dot(_g),behind=_t.dot(_g);
      const err=behind>0?side:Math.sign(side||1);_f.addScaledVector(tang,MASS*(9*err-5*P.v.dot(tang)))}}
    if(climbSeg&&climbSeg.kind==='vine'){   // rope climb: muscles move you along the vine and hold you there; across it the rope swings freely
      _f.addScaledVector(_d,MASS*(9*(_mv.dot(_d)*spd-P.v.dot(_d))+G*0.97*_d.y))}
    else{_f.y+=MASS*G*0.97;_g.copy(_mv).multiplyScalar(spd).sub(P.v);_f.addScaledVector(_g,MASS*9)}
    // posture: chest to the surface, spine along "up" of the surface
    _c.copy(_d);_b.copy(_n);_b.addScaledVector(_c,-_b.dot(_c)).normalize();_a.crossVectors(_c,_b);basisQ(_a,_c,_b,_qT);pdTorque(_qT,70,16,h,1,0.9);
    P.climbPhase+=h*mag*spd*3.2;climbLimbs(h,_mv,mag,spd)}
  else if(P.mode==='swing'){
    // a pendulum about the pivot (the grip, or the top of a vine rope). The stick sets the swing you want:
    //   W / A / D (any mix) = swing toward where you look / sideways, bigger with more stick;  S = brake to a stop;  nothing = it swings on and slowly dies down.
    // Muscles (hips and legs) put energy in or take it out with a force along the swing, in phase with the motion, and turn the swing plane.
    swingPivot(P.pivot);_kr2.subVectors(P.x,P.pivot);const Lr=Math.max(0.3,_kr2.length());_kr2.divideScalar(Lr);
    _kvt.copy(P.v).addScaledVector(_kr2,-P.v.dot(_kr2));
    const E=0.5*P.v.lengthSq()+G*(P.x.y-(P.pivot.y-Lr));P.swingE=E;P.swingAmp=Math.acos(clamp(1-E/(G*Lr),-1,1));
    const lift=hands>0&&((IN.hold[2]&&!P.grips[2])||(IN.hold[3]&&!P.grips[3]));
    if(mag>0.1&&!lift){heading(_khd);_krt.set(-_khd.z,0,_khd.x);
      const brake=IN.ly<-0.35&&Math.abs(IN.lx)<0.6;
      if(brake){_kdd.copy(_kvt).setY(0);if(_kdd.lengthSq()<1e-4)_kdd.copy(_khd)}else _kdd.copy(_khd).multiplyScalar(Math.max(0,IN.ly)).addScaledVector(_krt,IN.lx);
      let k=mag;
      for(let i=0;i<2;i++){const g=P.grips[i];if(g&&g.type==='seg'&&!g.seg.vert&&g.seg.kind!=='vine'&&!brake&&IN.brach)junction(g,i,_kdd)}
      // W / A / D always swing you, back and forth, for as long as you hold them. Hand-over-hand along a branch is Shift (L3) + direction.
      if(!brake&&IN.brach&&hands>0&&barAxis(_kba)){const al=_kdd.dot(_kba);if(Math.abs(al)>0.2){_ksm.copy(_kba).multiplyScalar(Math.sign(al));shimmy(h,Math.abs(al)*mag,_ksm);_f.addScaledVector(_ksm,MASS*(3*Math.abs(al)*mag*1.6-3*P.v.dot(_ksm)))}
        _kdd.addScaledVector(_kba,-al);k=mag*Math.min(1,_kdd.length())}
      if(_kdd.lengthSq()>0.04){_kdd.normalize();
        const At=brake?0:k*1.3,Et=G*Lr*(1-Math.cos(At));
        _kdt.copy(_kdd).addScaledVector(_kr2,-_kdd.dot(_kr2));const dtl=_kdt.length();
        if(dtl>0.2){_kdt.divideScalar(dtl);const vd=_kvt.dot(_kdt);const sgn=Math.abs(vd)>0.25?Math.sign(vd):1;
          if(!(brake&&Math.abs(vd)<0.25))_f.addScaledVector(_kdt,MASS*clamp(1.8*(Et-E)/Lr,-5.5,5.5)*sgn)}
        _kpe.crossVectors(_kdd,up).normalize();_kpe.addScaledVector(_kr2,-_kpe.dot(_kr2));_f.addScaledVector(_kpe,-MASS*3*_kvt.dot(_kpe))}}
    // posture: the body hangs in line with the pivot - head toward the hands, or head-down below the feet; chest turned toward where you look
    gripCentroid(hands>0?0:2,hands>0?2:4,_khc);if(hands>0)_ksp.subVectors(_khc,P.x);else _ksp.subVectors(P.x,_khc);_ksp.normalize();
    if(!lift){heading(_khd);holdPosture(_ksp,_khd.negate(),hands>0?34:26,h)}
    // leg-lift: hanging by the hands while asking for a foot grip swings the hips up toward the hands
    if(lift&&!P.cand[2]&&!P.cand[3]){const hg=P.grips[0]||P.grips[1];
      // feet still on the ground (reached the branch by rearing up): kick off to swing the legs up
      if(hg&&!(P.kickT>0)&&P.x.y-H(P.x.x,P.x.z)<0.6&&P.v.y<1){P.v.y+=3.4;P.kickT=0.8;ev('kick')}
      if(hg){limbRoot(P.grips[0]?0:1,_root);anchorOf(hg,_root,_e);toWorld(COLL[2].o,_cw);_g.subVectors(_e,_cw).normalize().multiplyScalar(MASS*7);applyForceAt(_g,_cw,h);_f.addScaledVector(_g,-0.6)}}
    P.kickT=(P.kickT||0)-h}
  else if(P.mode==='suspend'){
    // slung under spread holds: the limbs shuffle along the holds (shimmy) and the body is carried along; the spread grips resist swinging
    moveOnPlane(up,IN.lx,IN.ly,_ksm,false);shimmy(h,mag,_ksm);_mv.copy(_ksm);
    _g.copy(_mv).multiplyScalar((IN.sprint?1.8:1.2)*mag);_kvt.copy(P.v).setY(0);_g.sub(_kvt);_f.addScaledVector(_g,MASS*5);
    const kh=gripCentroid(0,2,_khc),kf=gripCentroid(2,4,_kfc);
    if(kh&&kf){_ksp.subVectors(_khc,_kfc);if(_ksp.lengthSq()<1e-4)_ksp.copy(up);_ksp.normalize();holdPosture(_ksp,_kdd.set(0,-1,0),30,h)}   // sloth hang: back to the ground, belly up to the branch
    else{_ksp.subVectors(kh?_khc:_kfc,P.x);if(!kh)_ksp.negate();_ksp.normalize();heading(_khd);holdPosture(_ksp,_khd.negate(),30,h)}
    P.w.multiplyScalar(Math.exp(-2*h))}
  else if(P.mode==='swim'){
    const atSurf=P.headDepth<0.3;moveOnPlane(up,IN.lx,IN.ly,_mv,false);
    if(!atSurf||camF.y<-0.42){_mv.copy(camF).multiplyScalar(IN.ly).addScaledVector(camR,IN.lx)}
    const st=(IN.sprint&&(P.stamInf||P.stam>0.05)?8:5)*mag;_f.addScaledVector(_mv,MASS*st);
    if(IN.jumpHeld&&!atSurf)_f.y+=MASS*5;
    // keep the head up at the surface (dog-paddle), streamline underwater
    if(atSurf&&!(camF.y<-0.42&&mag>0.1)){toWorld(COLL[0].o,_cw);_g.set(0,MASS*3.2*clamp(P.headDepth+0.12,0,0.5)/0.5,0);applyForceAt(_g,_cw,h)}
    _d.copy(mag>0.1?_mv:camF);if(atSurf){_d.y=Math.max(_d.y,0)*0.3;_d.addScaledVector(up,0.35)}_d.normalize();
    _b.copy(up).addScaledVector(_d,-up.dot(_d)).normalize();if(_b.lengthSq()<0.1)_b.set(0,0,1);_a.crossVectors(_d,_b);basisQ(_a,_d,_b,_qT);pdTorque(_qT,40,12,h,1,0.7);
    P.phase+=h*(2+mag*5)}
  else if(P.mode==='air'){
    // airborne: a monkey keeps its head up and its body facing where it looks (tail + limbs counter-rotate, like a cat's righting reflex).
    // The stick only nudges the flight path a little; it never spins the body, so run/sprint jumps don't tumble the view.
    const gyaw=Math.atan2(-camF.x,-camF.z);let dy=((gyaw-P.facing+Math.PI*3)%TAU)-Math.PI;if(camF.y<-0.97||camF.y>0.97)dy=0;P.facing+=dy*Math.min(1,h*3);
    // same four-legged posture as on the ground (spine forward, belly down), nose following the flight path a little
    _a.set(-Math.sin(P.facing),0,-Math.cos(P.facing));_a.y=0.22+clamp(P.v.y*0.05,-0.25,0.25);_a.normalize();_b.copy(up).addScaledVector(_a,-up.dot(_a)).normalize();_c.crossVectors(_a,_b);basisQ(_c,_a,_b,_qT);pdTorque(_qT,30,10,h,1,0.8);
    _f.addScaledVector(_a.set(-Math.sin(P.facing),0,-Math.cos(P.facing)),MASS*IN.ly*1.2)}
  else if(P.mode==='down'){if(P.slipT<=0)P.downT-=h;
    if(P.downT<0.5&&P.slipT<=0){_a.set(-Math.sin(P.facing),0,-Math.cos(P.facing)).addScaledVector(up,0.2).normalize();_b.copy(up).addScaledVector(_a,-up.dot(_a)).normalize();_c.crossVectors(_a,_b);basisQ(_c,_a,_b,_qT);pdTorque(_qT,60,14,h,1,0.6);_f.y+=MASS*G*0.9*(0.5-P.downT)*2}}
  // --- integrate ---
  P.v.addScaledVector(_f,h*INV_M);if(P.v.length()>30)P.v.setLength(30);
  P.x.addScaledVector(P.v,h);vdt+=P.v.length()*h;rotateBy(_a.copy(P.w).multiplyScalar(h));
  // --- constraints ---
  for(let i=0;i<4;i++){const g=P.grips[i];if(!g)continue;limbRoot(i,_root);anchorOf(g,_root,_e);_d.subVectors(_root,_e);const len=_d.length(),L0=LIMBS[i].L;
    // a fresh long-reach catch starts at the arm's current stretch and is reeled in (~2.2 m/s) instead of snapping the body in one substep
    if(g.L===undefined)g.L=Math.max(L0,len);g.L=Math.max(L0,g.L-2.2*h);const L=g.L;
    if(g.type==='seg'&&g.seg.kind==='vine'){const sv=g.seg;_d.subVectors(_root,sv.top);const D=_d.length(),Lr=(1-g.t)*sv.len+L;const rsj=P.mode==='climb'?1:0.3;   // hanging: shoulders/hips are ball joints, their muscles absorb most of a jerk's torque
    if(D>Lr){_d.divideScalar(D).negate();pbd(_root,_d,D-Lr,2e-6,h,rsj)}}
    else if(len>L){_d.divideScalar(len).negate();pbd(_root,_d,len-L,2e-6,h,P.mode==='climb'?1:0.3)}
    if(P.mode==='climb'&&len>0.62*L){limbRoot(i,_root);_d.subVectors(_root,_e);const l2=_d.length();if(l2>0.62*L){_d.divideScalar(l2).negate();pbd(_root,_d,l2-0.62*L,0.0025,h)}}}
  if(P.mode==='swing'||P.mode==='suspend')for(let i=0;i<4;i++){const g=P.grips[i];if(!g)continue;limbRoot(i,_root);let over;
    if(g.type==='seg'&&g.seg.kind==='vine')over=_root.distanceTo(g.seg.top)-((1-g.t)*g.seg.len+(g.L||LIMBS[i].L));else{anchorOf(g,_root,_e);over=_root.distanceTo(_e)-(g.L||LIMBS[i].L)}
    if(over>0.3){P.grips[i]=null;P.limbCd[i]=0.3;ev('release',{limb:i,auto:true,over:+over.toFixed(2)})}}
  collide(h);
  // --- velocities from positions ---
  P.v.subVectors(P.x,P.xp).divideScalar(h);
  _qa.copy(P.q).multiply(_qb.copy(P.qp).invert());if(_qa.w<0){_qa.x=-_qa.x;_qa.y=-_qa.y;_qa.z=-_qa.z;_qa.w=-_qa.w}P.w.set(_qa.x,_qa.y,_qa.z).multiplyScalar(2/h);
  {const wl=P.w.length();P.rawSpinPeak=Math.max(P.rawSpinPeak||0,wl);if(wl>14)P.w.multiplyScalar(14/wl)}
  {const sp=P.w.length();if(sp>(P.spinPeak||0)){P.spinPeak=sp;_kvo.copy(P.w).applyQuaternion(_qa.copy(P.q).invert());P.spinCtx={mode:P.mode,n,corr:+corr.toFixed(3),wb:[+(_kvo.x/D2R).toFixed(0),+(_kvo.y/D2R).toFixed(0),+(_kvo.z/D2R).toFixed(0)],v:+P.v.length().toFixed(2),g:P.grips.map(g=>g?(g.seg?g.seg.kind:g.kind):null),t:+gameTime.toFixed(2)}}}
  // contact friction / restitution (velocity level)
  for(const ct of contacts){_r.subVectors(ct.p,P.x);_vr.crossVectors(P.w,_r).add(P.v);const vn=_vr.dot(ct.n);_t.copy(_vr).addScaledVector(ct.n,-vn);const vt=_t.length();
    if(vt>1e-4){_t.divideScalar(vt);_a.crossVectors(_r,_t);invIw(_a,_b);const wt=INV_M+_a.dot(_b);const J=Math.min(vt/wt,ct.mu*Math.abs(ct.l)/h*0.9);_g.copy(_t).multiplyScalar(-J);applyImpulseAt(_g,ct.p)}
    if(ct.vin<-1.5){_r.subVectors(ct.p,P.x);_vr.crossVectors(P.w,_r).add(P.v);const vn2=_vr.dot(ct.n);const want=-ct.vin*ct.e;if(vn2<want){_a.crossVectors(_r,ct.n);invIw(_a,_b);const wn=INV_M+_a.dot(_b);_g.copy(ct.n).multiplyScalar((want-vn2)/wn);applyImpulseAt(_g,ct.p)}}}
  // --- bookkeeping: landings, falls, stamina, breath ---
  let imp=0,impKind='';for(const ct of contacts)if(-ct.vin>imp){imp=-ct.vin;impKind=ct.kind}
  if(imp>4&&P.airT>0.15){P.landDip=Math.min(0.22,imp*0.02);AU.land(imp,impKind==='ground'?matAt(P.x.x,P.x.z):impKind);SFX.landT=gameTime;rumble(Math.min(1,imp*0.08),0.3,120);ev('land',{v:+imp.toFixed(1),kind:impKind});
    if(imp>9.5){P.impact=imp;P.lastImpactKind=impKind;if(imp>13){P.downT=1.4;P.slipT=0.01}}}
  if(P.mode==='air'||P.mode==='down'&&P.slipT>0){P.airT+=h}else P.airT=0;
  const load=P.mode==='swing'?(n===1?(P.grips[0]||P.grips[1]?0.045:0.03):0.02):P.mode==='suspend'?0.01:P.mode==='climb'?0.02*(0.4+mag):P.mode==='swim'?0.012+mag*0.02:P.mode==='ground'?(IN.sprint&&mag>0.2?0.03:-0.1):P.mode==='air'?0:-0.05;
  if(!P.stamInf)P.stam=clamp(P.stam-load*h*(TOD.rain>0.3&&load>0?1.4:1),0,1);else P.stam=1;
  if(P.headDepth>0.02){P.oxy=Math.max(0,P.oxy-h/32)}else P.oxy=Math.min(1,P.oxy+h/4);
  P.wet=P.inWater?1:Math.max(TOD.rain*0.7,P.wet-h/90);
  const disp=P.x.distanceTo(P.xp);AUDIT.maxCorr=Math.max(AUDIT.maxCorr,corr);if(disp>vdt+corr+0.02){AUDIT.teleports++;ev('audit_jump',{d:+disp.toFixed(3)})}
  P.lastEnd.copy(P.x);
}
function addContact(p,n,l,vin,mu,e,kind){contacts.push({p:p.clone(),n:n.clone(),l,vin,mu,e,kind})}
const _vp=new V();
function contactVin(p,n){_r.subVectors(p,P.x);_vp.crossVectors(P.w,_r).add(P.v);return _vp.dot(n)}
function collide(h){
  for(let k=0;k<3;k++){const c=COLL[k];toWorld(c.o,_cw);
    // terrain
    const gy=H(_cw.x,_cw.z);Hn(_cw.x,_cw.z,_n);const sd=(_cw.y-gy)*_n.y-c.r;
    if(sd<0){_e.copy(_cw).addScaledVector(_n,-c.r);const vin=contactVin(_e,_n);const l=pbd(_e,_n,-sd,0,h);addContact(_e,_n,l,vin,P.slipT>0?0.08:P.inWater?0.25:0.9,0.12,vin<-6?matAt(_cw.x,_cw.z):'ground');toWorld(c.o,_cw)}
    // tree segments
    for(const s of query(_cw,c.r+1.2)){if(s.kind==='vine'||(s===P.ignoreSeg&&P.ignoreT>0))continue;if(_cw.distanceTo(s.c)>s.rad+c.r+0.2)continue;
      const t=segT(_cw,s);segPt(s,t,_pt);_d.subVectors(_cw,_pt);const d=_d.length(),md=s.cr+c.r;
      if(d<md&&d>1e-5){_d.divideScalar(d);_e.copy(_cw).addScaledVector(_d,-c.r);const vin=contactVin(_e,_d);const l=pbd(_e,_d,md-d,0,h);addContact(_e,_d,l,vin,TOD.rain>0.3?0.5:0.8,0.05,'wood');toWorld(c.o,_cw)}}
    // boulders
    for(const b of boulderNear(_cw,c.r+0.3,_bl)){const sdb=boulderSD(b,_cw,_d)-c.r;if(sdb<0){_e.copy(_cw).addScaledVector(_d,-c.r);const vin=contactVin(_e,_d);const l=pbd(_e,_d,-sdb,0,h);addContact(_e,_d,l,vin,0.8,0.1,'rock');toWorld(c.o,_cw)}}}
  // world bounds
  const lim=340;for(const k of ['x','z']){const c=k==='x'?IC.x:IC.z;if(Math.abs(P.x[k]-c)>lim){const dd=c+Math.sign(P.x[k]-c)*lim-P.x[k];P.x[k]+=dd;corr+=Math.abs(dd)}}
}
/* ----- climbing limbs: slide along branches/trunks hand-over-hand, step across rock ----- */
function climbLimbs(h,mv,mag,spd){
  let inTransit=0;for(let i=0;i<4;i++)if(P.transit[i]>0)inTransit++;
  for(let i=0;i<4;i++){const g=P.grips[i];if(!g)continue;limbRoot(i,_root);
    if(g.type==='seg'){const s=g.seg;
      // follow trunk chains (e.g. palm segments, trunk halves)
      if(mag>0.05){_tmp.copy(_root).addScaledVector(mv,LIMBS[i].L*0.9);let tt=segT(_tmp,s);const md=spd*1.25*h/s.len;
        const ph=Math.sin(P.climbPhase+(i===0||i===3?0:Math.PI))*0.5+0.5;g.t+=clamp(tt-g.t,-md,md)*(0.4+ph);
        if(g.t>0.995&&s.next&&mv.dot(s.ab)>0){g.seg=s.next;g.t=0.01}else if(g.t<0.005&&s.prev&&mv.dot(s.ab)<0){g.seg=s.prev;g.t=0.99}}
      anchorOf(g,_root,_e);if(_e.distanceTo(_root)>LIMBS[i].L+0.42){P.grips[i]=null;ev('release',{limb:i,auto:true})}}   // > grab reach, so a fresh long-reach grab isn't dropped and re-grabbed every frame
    else{ // rock: step a limb forward when it trails, keeping at least two others planted
      anchorOf(g,_root,_e);_d.subVectors(_e,_root);const dist=_d.length();
      if(mag>0.1&&inTransit===0&&nGrips()>=3&&(_d.dot(mv)<-0.15*LIMBS[i].L||dist>0.9*LIMBS[i].L)){
        _tmp.copy(_root).addScaledVector(mv,LIMBS[i].L*0.55);const ng=findGrab(i,true,_tmp);if(ng&&ng.p&&ng.p.distanceTo(g.p)>0.08){P.grips[i]=null;P.transit[i]=0.14;P.pending=P.pending||[];P.pending[i]=ng;inTransit++;}}
      else if(dist>LIMBS[i].L+0.25){P.grips[i]=null;ev('release',{limb:i,auto:true})}}}
  if(P.pending)for(let i=0;i<4;i++){const ng=P.pending[i];if(ng&&P.transit[i]<=0){if(IN.hold[i]&&!P.relatch[i])P.grips[i]=ng;P.pending[i]=null}}
  // pull over the top of a rock face / boulder when the way up runs out
  if(mag>0.3&&mv.y>0.5&&!P.grips.some(g=>g&&g.type==='seg')){_tmp.copy(P.x).addScaledVector(mv,0.5).add(_a.set(0,1.0,0));const gpm=groundProbe(_tmp),gy=gpm.y;_n.copy(gpm.n);   // terrain or the top of a boulder
    if(_n.y>0.8&&gy<P.x.y+0.9&&gy>P.x.y-0.2){P.grips=[null,null,null,null];P.pending=[null,null,null,null];P.relatch=[true,true,true,true];P.leftT=0.3;P.cooldown=0.35;
      const vy=clamp(Math.sqrt(2*G*Math.max(0.05,gy+0.45-P.x.y)),1.2,3.6);P.v.set(mv.x*1.4,vy,mv.z*1.4);ev('mantle')}}
  // topped out: the surface under you is walkable and you're at standing height - stand up instead of clinging
  if(!P.grips.some(g=>g&&g.type==='seg')){toWorld(COLL[2].o,_tmp);const gt=groundProbe(_tmp.set(P.x.x,P.x.y,P.x.z));if(gt.kind==='rock'&&gt.n.y>0.8&&P.x.y-gt.y<0.5){P.grips=[null,null,null,null];P.pending=[null,null,null,null];P.relatch=[true,true,true,true];P.cooldown=0.3;ev('topout')}}
}
// a hand at the end of a branch, moving on along a branch that joins there, crosses onto it (junction)
function junction(g,i,mv){if(!(g.t>0.99||g.t<0.01))return false;segPt(g.seg,g.t,_jp);let bj=null,bd=0.3;
  for(const s2 of query(_jp,0.6)){if(s2===g.seg||s2.vert||s2.kind==='vine')continue;const t2=segT(_jp,s2);segPt(s2,t2,_je);const dj=_je.distanceTo(_jp)-s2.r;
    if(dj<bd&&t2>0.02&&t2<0.98&&Math.abs(mv.dot(s2.ab))/s2.len>0.45){bd=dj;bj={s2,t2}}}
  if(!bj)return false;g.seg=bj.s2;g.t=bj.t2;ev('junction',{limb:i,seg:bj.s2.name||bj.s2.id});return true}
function shimmy(h,mag,mv){if(mag<0.08)return;_mv.copy(mv);const sp=(IN.sprint?2.4:1.6)*mag;
  for(let i=0;i<4;i++){const g=P.grips[i];if(!g||g.type!=='seg'||g.seg.vert)continue;limbRoot(i,_root);_tmp.copy(_root).addScaledVector(_mv,LIMBS[i].L*0.9);const tt=segT(_tmp,g.seg),md=sp*h/g.seg.len;g.t+=clamp(tt-g.t,-md,md);
    junction(g,i,_mv)}
  if(nGrips()>=2)for(let i=0;i<4;i++){const g=P.grips[i];if(!g||IN.src[i])continue;limbRoot(i,_root);anchorOf(g,_root,_e);_d.subVectors(_e,_root);if(_d.length()>LIMBS[i].L*0.96&&_d.dot(_mv)<-0.15){P.grips[i]=null;P.limbCd[i]=0.35;ev('release',{limb:i,auto:true})}}}
/* ----- slipping on a peel ----- */
function slip(){if(P.slipT>0||P.mode!=='ground')return;P.slipT=0.45;P.downT=1.3;_a.set(-Math.sin(P.facing),0,-Math.cos(P.facing));P.v.addScaledVector(_a,2.4).add(_b.set(0,1.6,0));
  _c.set(1,0,0).applyQuaternion(P.q);P.w.addScaledVector(_c,9);AU.slip();ev('slip');rumble(0.7,0.7,200)}

/* ================= sound from the body: footfalls, climbing, swing passes, strokes, breath ================= */
const SFX={step:0,climb:0,side:0,swim:0,under:0,mode:'',vy:0,landT:-9};const _sx=new V();
function sfxFrame(dt){if(!AU.ctx)return;const sp=Math.hypot(P.v.x,P.v.z);
  if(P.mode==='ground'&&sp>0.35){const k=Math.floor(P.phase/(Math.PI/2));if(k!==SFX.step){SFX.step=k;   // four footfalls per stride
    const kind=P.inWater?'water':GP.kind==='branch'?'wood':GP.kind==='rock'?'rock':matAt(P.x.x,P.x.z);AU.step(kind,sp,k%2?0.3:-0.3)}}
  if(P.mode==='climb'){const k=Math.floor(P.climbPhase/Math.PI);if(k!==SFX.climb){SFX.climb=k;const g=P.grips.find(Boolean);if(g)AU.grip(g.seg?g.seg.kind:g.kind,0.4)}}
  if(P.mode==='swing'&&P.swingAmp>0.3){_sx.subVectors(P.x,P.pivot).setY(0);const side=Math.sign(_sx.x*P.v.x+_sx.z*P.v.z);   // passing the bottom of the arc
    if(SFX.side<0&&side>0){AU.whoosh(P.v.length());const g=P.grips.find(Boolean);if(g&&g.seg)AU.creak(Math.min(0.08,0.03+P.swingAmp*0.04),g.seg.kind==='vine'?90:70,0.45)}SFX.side=side}else SFX.side=0;
  if(P.mode==='swim'&&Math.hypot(IN.lx,IN.ly)>0.2){const k=Math.floor(P.phase/Math.PI);if(k!==SFX.swim){SFX.swim=k;AU.paddle(P.headDepth>0.15)}}
  // landing on your feet (the legs take it before the body touches): softer than a body impact
  if(P.mode==='ground'&&SFX.mode==='air'&&gameTime-SFX.landT>0.3&&SFX.vy<-1.5){const kind=P.inWater?'water':GP.kind==='branch'?'wood':GP.kind==='rock'?'rock':matAt(P.x.x,P.x.z);AU.land(-SFX.vy*0.6,kind);AU.step(kind,4,-0.2);AU.step(kind,4,0.2)}
  SFX.mode=P.mode;SFX.vy=P.v.y;
  if(P.headDepth>0.25)SFX.under+=dt;else if(P.headDepth<0){if(SFX.under>2.5)AU.gasp();SFX.under=0}}

/* ================= camera ================= */
let smSpeed=0;const _cp=new V(),_kcn=new V(),_kcq=new V();
function updateCamera(dt){
  P.landDip*=Math.exp(-dt*6);
  toWorld(COLL[0].o,_cp);_cp.addScaledVector(camF,0.05).addScaledVector(camU,0.03);_cp.y-=P.landDip;
  // the eye never goes inside rock, ground or wood: measure how deep the physics let it get (diagnostic), then keep a near-plane margin
  {const m=0.075;let pen=0;
    for(const b of boulderNear(_cp,0.3,_bl)){const sd=boulderSD(b,_cp,_kcn);pen=Math.max(pen,-sd);if(sd<m)_cp.addScaledVector(_kcn,m-sd)}
    const gy=H(_cp.x,_cp.z);Hn(_cp.x,_cp.z,_kcn);const sdt=(_cp.y-gy)*_kcn.y;pen=Math.max(pen,-sdt);if(sdt<m)_cp.addScaledVector(_kcn,m-sdt);
    for(const s of query(_cp,1.5)){if(s.kind==='vine')continue;const t=segT(_cp,s);segPt(s,t,_kcq);_kcn.subVectors(_cp,_kcq);const d=_kcn.length(),vr=s.r*(1-0.28*t*(s.kind==='trunk'||s.kind==='branch'||s.kind==='post'?1:0));pen=Math.max(pen,vr-d);const md=s.r+m;if(d<md&&d>1e-5)_cp.addScaledVector(_kcn.divideScalar(d),md-d)}
    P.eyePen=pen;P.eyePenMax=Math.max(P.eyePenMax||0,pen)}
  camera.position.copy(_cp);camera.quaternion.copy(P.gaze);
  smSpeed+=(P.v.length()-smSpeed)*Math.min(1,dt*3);
  const fovT=S.fov+(S.dynFov&&!S.comfort?clamp((smSpeed-3.5)*1.3,0,14):0);P.fov+=(fovT-P.fov)*Math.min(1,dt*4);camera.fov=P.fov;camera.updateProjectionMatrix();
  head.copy(camera.position)}
