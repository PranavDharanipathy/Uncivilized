/* ================= shared shapes ================= */
// a banana finger: curved, tapered, five-sided like the real thing; bends UP toward the light (negative geotropism)
const fingerGeo=(()=>{const pts=[];for(let i=0;i<=8;i++){const t=i/8;pts.push(new V(Math.sin(t*1.1)*0.07,t*0.2,0))}const curve=new THREE.CatmullRomCurve3(pts);
  const g=new THREE.TubeGeometry(curve,14,0.024,5,false);const p=g.attributes.position,u=g.attributes.uv;
  for(let i=0;i<p.count;i++){const t=u.getX(i),c=curve.getPoint(t);const k=0.35+0.65*Math.sin(Math.PI*clamp(t*1.08,0,1));p.setXYZ(i,c.x+(p.getX(i)-c.x)*k,c.y+(p.getY(i)-c.y)*k,c.z+(p.getZ(i)-c.z)*k)}
  g.computeVertexNormals();return g})();
// fish: fusiform body with elliptical cross-section, forked caudal fin, dorsal + pectoral fins; countershaded (dark back, silver belly)
function fishGeometry(len,hgt,wid,top,belly,stripe){const segs=14,ring=10,pos=[],col=[],idx=[];const c1=new THREE.Color(top),c2=new THREE.Color(belly),c3=new THREE.Color(stripe||top);
  const prof=t=>Math.pow(Math.sin(Math.PI*clamp(t,0,1)),0.75)*(t<0.12?0.85+t*1.2:1)*(t>0.82?Math.max(0.18,1-(t-0.82)*4):1);
  for(let i=0;i<=segs;i++){const t=i/segs,x=(0.5-t)*len,r=prof(t);for(let j=0;j<ring;j++){const a=j/ring*TAU,y=Math.sin(a)*hgt*0.5*r,z=Math.cos(a)*wid*0.5*r;pos.push(x,y,z);
    const k=smooth(-0.3,0.5,Math.sin(a));const c=c2.clone().lerp(c1,k);if(stripe&&Math.sin(t*24)>0.55&&k>0.3)c.lerp(c3,0.6);col.push(c.r,c.g,c.b)}}
  for(let i=0;i<segs;i++)for(let j=0;j<ring;j++){const a=i*ring+j,b=i*ring+(j+1)%ring,c=a+ring,d=b+ring;idx.push(a,c,b,b,c,d)}
  const fin=(verts,cc)=>{const o=pos.length/3;verts.forEach(v=>{pos.push(...v);col.push(cc.r,cc.g,cc.b)});idx.push(o,o+1,o+2,o,o+2,o+1);if(verts.length===4)idx.push(o,o+2,o+3,o,o+3,o+2)};
  const tx=-len*0.5;fin([[tx+0.03*len,0,0],[tx-0.22*len,hgt*0.55,0],[tx-0.12*len,0,0],[tx-0.22*len,-hgt*0.55,0]],c1);          // caudal (forked)
  fin([[len*0.12,hgt*0.45,0],[-len*0.12,hgt*0.85,0],[-len*0.22,hgt*0.4,0]],c1);                                                // dorsal
  fin([[len*0.22,-hgt*0.12,wid*0.4],[len*0.05,-hgt*0.3,wid*0.95],[len*0.12,-hgt*0.12,wid*0.45]],c2);fin([[len*0.22,-hgt*0.12,-wid*0.4],[len*0.12,-hgt*0.12,-wid*0.45],[len*0.05,-hgt*0.3,-wid*0.95]],c2);
  // eyes
  const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(pos,3));g.setAttribute('color',new THREE.Float32BufferAttribute(col,3));g.setIndex(idx);g.computeVertexNormals();return g}

/* ================= items ================= */
const ITEMS=[];
const DEF={coconut:{r:0.12,mass:1.4,rho:620,e:0.3},banana:{r:0.05,mass:0.15,rho:930,e:0.2},peel:{r:0.05,mass:0.04,rho:450,e:0.05},fish:{r:0.07,mass:0.35,rho:1040,e:0.1},shell:{r:0.1,mass:0.25,rho:500,e:0.2}};
const HARD={rock:1,cliff:1,wood:0.85,grass:0.3,ground:0.3,mud:0.15,sand:0.2,water:0};
const huskMat=[C(0x6b8a2c),C(0x8a6a3a),C(0x5a4026)].map(c=>new THREE.MeshStandardMaterial({color:c,roughness:0.85}));
const meatMat=new THREE.MeshStandardMaterial({color:C(0xf4f1e6),roughness:0.6}),crackMat=new THREE.MeshBasicMaterial({color:0x1a1208});
const nutGeo=new THREE.SphereGeometry(0.12,16,12).scale(1,1.12,1);{const p=nutGeo.attributes.position;for(let i=0;i<p.count;i++){const x=p.getX(i),z=p.getZ(i),a=Math.atan2(z,x);const k=1+0.04*Math.cos(a*3);p.setX(i,x*k);p.setZ(i,z*k)}nutGeo.computeVertexNormals()}
const halfGeo=new THREE.SphereGeometry(0.12,14,8,0,TAU,0,Math.PI/2).scale(1,1.12,1),halfIn=new THREE.CircleGeometry(0.105,16).rotateX(Math.PI/2);
const crackGeo=new THREE.TorusGeometry(0.121,0.005,4,28).rotateX(Math.PI/2);
const bananaItemMat=new THREE.MeshStandardMaterial({roughness:0.55});
const peelGeo=(()=>{const g=new THREE.BufferGeometry(),pos=[],idx=[];for(let k=0;k<4;k++){const a=k/4*TAU+0.3,o=pos.length/3;for(let i=0;i<=5;i++){const t=i/5,r=t*0.11,w=0.022*Math.sin(Math.PI*clamp(t*1.1,0,1))+0.004;
  const cx=Math.cos(a)*r,cz=Math.sin(a)*r,y=0.012*Math.sin(t*3)+0.01;pos.push(cx-Math.sin(a)*w,y,cz+Math.cos(a)*w,cx+Math.sin(a)*w,y,cz-Math.cos(a)*w)}
  for(let i=0;i<5;i++){const b=o+i*2;idx.push(b,b+1,b+2,b+1,b+3,b+2)}}g.setAttribute('position',new THREE.Float32BufferAttribute(pos,3));g.setIndex(idx);g.computeVertexNormals();return g})();
const caughtFishGeo=fishGeometry(0.26,0.08,0.04,0x4d6a5a,0xd8dcd6,0x2f4a3a);
function makeItem(type,p,opts={}){const it=Object.assign({type,p:p.clone(),v:new V(),q:new Q().setFromEuler(new THREE.Euler(R()*3,R()*3,R()*3)),spin:new V(),state:'free',hand:-1,rest:false,restT:0,age:0,id:ITEMS.length},DEF[type],opts);
  const g=new THREE.Group();
  if(type==='coconut'){it.nut=it.nut||'intact';it.water=it.water??1;it.meat=it.meat??1;it.crack=0;it.mat=huskMat[opts.ripe>0.6?1:0];
    it.whole=new THREE.Mesh(nutGeo,it.mat);it.whole.castShadow=true;g.add(it.whole);it.crackLine=new THREE.Mesh(crackGeo,crackMat);it.crackLine.visible=false;g.add(it.crackLine);
    it.halves=new THREE.Group();for(const sd of[1,-1]){const h=new THREE.Group();const sh=new THREE.Mesh(halfGeo,it.mat);const mt=new THREE.Mesh(halfIn,meatMat);h.add(sh,mt);if(sd<0)h.rotation.x=Math.PI;h.position.x=sd*0.09;h.rotation.z=sd*0.5;sh.castShadow=true;it.halves.add(h)}
    it.halves.visible=false;g.add(it.halves)}
  else if(type==='banana'){it.mat=bananaItemMat.clone();it.mat.color.copy(bananaColor(it.ripe??0.8));const m=new THREE.Mesh(fingerGeo,it.mat);m.position.y=-0.1;m.castShadow=true;g.add(m)}
  else if(type==='peel'){it.mat=new THREE.MeshStandardMaterial({side:THREE.DoubleSide,roughness:0.7,color:bananaColor(0.9)});const m=new THREE.Mesh(peelGeo,it.mat);m.castShadow=true;g.add(m);it.life=180}
  else if(type==='fish'){const m=new THREE.Mesh(caughtFishGeo,new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.4,metalness:0.2}));m.castShadow=true;g.add(m)}
  else if(type==='shell'){it.mat=huskMat[2];for(const sd of[1,-1]){const h=new THREE.Mesh(halfGeo,it.mat);h.position.x=sd*0.1;if(sd<0)h.rotation.x=Math.PI;h.castShadow=true;g.add(h)}it.life=240}
  it.g=g;g.position.copy(p);scene.add(g);ITEMS.push(it);return it}
function bananaColor(r){const c=new THREE.Color();if(r<0.5)c.setRGB(lerp(0.35,0.75,r*2),lerp(0.55,0.72,r*2),lerp(0.12,0.1,r*2));else c.setRGB(lerp(0.92,0.95,r-0.5),lerp(0.8,0.7,(r-0.5)*2),0.15);return c.convertSRGBToLinear()}
function setNut(it,s){it.nut=s;it.whole.visible=s!=='broken';it.crackLine.visible=s==='cracked';it.halves.visible=s==='broken';if(s==='broken'){it.water=0}}
// coconuts on every palm
PALMS.forEach(Pm=>Pm.slots.forEach(sp=>{const it=makeItem('coconut',sp,{ripe:R()});it.state='tree';it.palm=Pm;Pm.nuts=(Pm.nuts||0)+1}));
/* ----- banana bunches: every finger is an instance you can pick ----- */
const FINGERS=[];BPLANTS.forEach(B=>B.fingers.forEach(f=>{f.plant=B;FINGERS.push(f)}));
const fingerMesh=new THREE.InstancedMesh(fingerGeo,new THREE.MeshStandardMaterial({roughness:0.55}),FINGERS.length);
function placeFinger(i){const f=FINGERS[i];if(f.taken){fingerMesh.setMatrixAt(i,_m.makeScale(0,0,0));return}
  _q.setFromEuler(new THREE.Euler(-0.5,-f.a+Math.PI/2,0,'YXZ'));_s.setScalar(1);_p.copy(f.p);fingerMesh.setMatrixAt(i,_m.compose(_p,_q,_s));fingerMesh.setColorAt(i,bananaColor(f.ripe))}
FINGERS.forEach((f,i)=>placeFinger(i));fingerMesh.castShadow=true;scene.add(fingerMesh);
function ripenBananas(dt){for(let i=0;i<FINGERS.length;i++){const f=FINGERS[i];if(f.taken||f.ripe>=1)continue;f.ripe=Math.min(1,f.ripe+dt/2400);if((i+Math.floor(gameTime))%240===0){placeFinger(i);fingerMesh.instanceColor.needsUpdate=true;fingerMesh.instanceMatrix.needsUpdate=true}}}

/* ----- item physics ----- */
const _ip=new V(),_in=new V(),_iv=new V(),_iw={y:-1e9,kind:'',cur:new V(),fresh:true};
function itemImpact(it,speed,kind){if(it.type!=='coconut'||it.nut==='broken')return;const hard=HARD[kind]??0.3;
  const crackAt=hard>0.7?6.5:10.5,breakAt=hard>0.7?10.5:11.6;
  if(speed>=breakAt){setNut(it,'broken');AU.breakNut();PART.emit(it.p,40,2.2,0xeef6ff,1.2);PART.emit(it.p,10,1,0xf4f1e6,1);ev('coconut_break',{speed:+speed.toFixed(1),kind});toastMaybe('The coconut split — the water spilled out','You can still eat the meat')}
  else if(speed>=crackAt&&it.nut==='intact'){setNut(it,'cracked');AU.crack();ev('coconut_crack',{via:'impact',speed:+speed.toFixed(1),kind});toastMaybe('Cracked it!','Use it to drink the water')}
  else if(speed>2)AU.thud(speed*0.4)}
function updateItems(dt){
  const steps=Math.ceil(dt/(1/120)),h=dt/steps;
  for(let k=ITEMS.length-1;k>=0;k--){const it=ITEMS[k];if(it.state==='gone')continue;
    if(it.life){it.age+=dt*(1+P.wet*0);if(it.type==='peel'){const a=clamp(it.age/it.life,0,1);it.mat.color.copy(bananaColor(0.9)).lerp(new THREE.Color(0.12,0.07,0.02),smooth(0.05,0.6,a));it.g.scale.setScalar(1-smooth(0.7,1,a)*0.9)}
      if(it.age>=it.life&&it.state==='free'){it.state='gone';scene.remove(it.g);if(it.type==='peel')ev('peel_decayed');continue}}
    if(it.state==='held'){const hp=handPos(it.hand);it.p.copy(hp);it.g.position.copy(hp);it.g.quaternion.copy(P.gaze);continue}
    if(it.state!=='free'||it.rest){it.g.position.copy(it.p);continue}
    for(let s=0;s<steps;s++){
      it.v.y-=G*h;const wi=waterInfo(it.p.x,it.p.z,_iw);const sub=clamp((wi.y-(it.p.y-it.r))/(2*it.r),0,1);
      if(sub>0){const V_=it.mass/it.rho;it.v.y+=1000*G*V_*sub/it.mass*h;_iv.copy(wi.cur).sub(it.v);it.v.addScaledVector(_iv,Math.min(1,h*3*sub));if(!it.wet&&sub>0.2){it.wet=true;if(it.v.length()>2)splash(it.p,it.v.length()*0.5)}}
      else{it.wet=false;it.v.multiplyScalar(1-0.01*h)}
      it.p.addScaledVector(it.v,h);
      // terrain
      const gy=H(it.p.x,it.p.z);if(it.p.y-it.r<gy){Hn(it.p.x,it.p.z,_in);const vn=it.v.dot(_in);it.p.y=gy+it.r;if(vn<0){const kind=vn<-2?matAt(it.p.x,it.p.z):'ground';itemImpact(it,-vn,kind);it.v.addScaledVector(_in,-(1+it.e)*vn);
        _iv.copy(it.v).addScaledVector(_in,-it.v.dot(_in));it.v.addScaledVector(_iv,-Math.min(1,h*(it.type==='coconut'?2.5:8)));it.spin.crossVectors(_in,it.v).divideScalar(it.r)}}
      // tree parts
      for(const sg of query(it.p,it.r+0.6)){if(sg.kind==='vine')continue;const t=segT(it.p,sg);segPt(sg,t,_ip);_in.subVectors(it.p,_ip);const d=_in.length(),md=sg.cr+it.r;
        if(d<md&&d>1e-5){_in.divideScalar(d);it.p.addScaledVector(_in,md-d);const vn=it.v.dot(_in);if(vn<0){itemImpact(it,-vn,'wood');it.v.addScaledVector(_in,-(1+it.e)*vn);it.v.multiplyScalar(0.97)}}}
      for(const b of boulderNear(it.p,it.r+0.2,_bl)){const sd=boulderSD(b,it.p,_in)-it.r;if(sd<0){it.p.addScaledVector(_in,-sd);const vn=it.v.dot(_in);if(vn<0){itemImpact(it,-vn,'rock');it.v.addScaledVector(_in,-(1+it.e)*vn)}}}}
    if(it.spin.lengthSq()>1e-6){_qa.setFromAxisAngle(_ip.copy(it.spin).normalize(),it.spin.length()*dt);it.q.premultiply(_qa);it.spin.multiplyScalar(Math.exp(-dt*1.5))}
    if(it.v.lengthSq()<0.0025&&Math.abs(it.p.y-it.r-H(it.p.x,it.p.z))<0.03){it.restT+=dt;if(it.restT>1){it.rest=true;it.v.set(0,0,0)}}else it.restT=0;
    it.g.position.copy(it.p);it.g.quaternion.copy(it.q)}}
const wake=it=>{it.rest=false;it.restT=0};

/* ----- hands: what is in reach, picking, using, throwing ----- */
const itemCand=[null,null];
function handPos(i){const s=LIMBS[i].side;return _hp.copy(head).addScaledVector(camF,0.34).addScaledVector(camU,-0.17).addScaledVector(camR,s*0.13)}const _hp=new V();
function findItem(i){if(P.held[i])return null;limbRoot(i,_root);const reach=LIMBS[i].L+0.3;let best=null,bs=1e9;
  const score=(p)=>{const d=_root.distanceTo(p);if(d>reach)return 1e9;_t.subVectors(p,head);const L=_t.length()||1;const an=Math.acos(clamp(_t.dot(camF)/L,-1,1));if(an>0.75)return 1e9;return d*0.6+an};
  for(const it of ITEMS){if(it.state!=='free'&&it.state!=='tree')continue;if(Math.abs(it.p.x-_root.x)>reach+0.3||Math.abs(it.p.z-_root.z)>reach+0.3)continue;const sc=score(it.p);if(sc<bs){bs=sc;best={item:it}}}
  for(const B of BPLANTS){if(Math.abs(B.bunchTop.x-_root.x)>reach+0.6||Math.abs(B.bunchTop.z-_root.z)>reach+0.6)continue;
    for(const f of B.fingers){if(f.taken)continue;const sc=score(f.p)+0.05;if(sc<bs){bs=sc;best={finger:f}}}}
  if(best)best.score=bs;return best}
function pickUp(i,c){if(c.finger){const f=c.finger;f.taken=true;placeFinger(FINGERS.indexOf(f));fingerMesh.instanceMatrix.needsUpdate=true;const it=makeItem('banana',f.p,{ripe:f.ripe});it.state='held';it.hand=i;P.held[i]=it;ev('pick',{what:'banana',ripe:+f.ripe.toFixed(2)})}
  else{const it=c.item;if(it.state==='tree'&&it.palm)it.palm.nuts--;it.state='held';it.hand=i;wake(it);P.held[i]=it;ev('pick',{what:it.type,nut:it.nut||null,from:it.palm?'palm':'ground'});it.palm=null}
  if(P.grips[i]){P.grips[i]=null}AU.pick(P.held[i]?P.held[i].type:'')}
function releaseItem(i,throwIt){const it=P.held[i];if(!it)return;P.held[i]=null;it.state='free';it.hand=-1;wake(it);it.p.copy(handPos(i));
  it.v.copy(P.v);if(throwIt){it.v.addScaledVector(camF,9).addScaledVector(up,1.2);it.spin.set(R()*8,R()*8,R()*8);AU.throwS()}
  ev(throwIt?'throw':'drop',{what:it.type,nut:it.nut||null,h:+(it.p.y-H(it.p.x,it.p.z)).toFixed(2)});P.handLock[i]=true}
// hard things near a hand you can smash a coconut on
function hardNear(p){for(const b of boulderNear(p,0.6,_bl)){if(p.distanceTo(b.c)<b.r+0.55)return'rock'}
  for(const s of query(p,0.8)){if(!s.hard)continue;const t=segT(p,s);segPt(s,t,_pt);if(p.distanceTo(_pt)<s.r+0.5)return'wood'}
  const gy=H(p.x,p.z);if(p.y-gy<0.7&&matAt(p.x,p.z)==='rock')return'rock';return null}
function useItem(i){const it=P.held[i];if(!it)return false;
  if(it.type==='banana'){const ripe=it.ripe??0.8;const food=ripe>0.45?18:7;feed(food,ripe>0.45?3:-2,ripe>0.45?'a ripe banana':'an unripe banana');AU.eat();if(ripe>0.45)AU.chatter();ev('eat',{what:'banana',ripe:+ripe.toFixed(2)});
    scene.remove(it.g);it.state='gone';const pe=makeItem('peel',handPos(i));pe.state='held';pe.hand=i;P.held[i]=pe;toastMaybe(ripe>0.45?'Mmm, banana':'Ugh — unripe','Throw the peel away');return true}
  if(it.type==='coconut'){
    if(it.nut==='intact'){const hard=hardNear(handPos(i).clone());if(!hard){toastMaybe('Need something hard','Smash it on rock or wood');return false}
      it.crack+=0.36+R()*0.1;AU.crack();P.landDip=0.04;rumble(0.6,0.4,90);PART.emit(handPos(i),6,1,0x8a6a3a,1);ev('smash',{on:hard,progress:+it.crack.toFixed(2)});
      if(it.crack>=1){setNut(it,'cracked');ev('coconut_crack',{via:'smash',on:hard});toastMaybe('Cracked open!','Use again to drink')}return true}
    if(it.nut==='cracked'&&it.water>0){it.water=0;drink(35,'coconut water');AU.drink();ev('drink',{src:'coconut'});toastMaybe('Coconut water','Use again to eat the meat');return true}
    if(it.meat>0){it.meat=0;feed(28,0,'coconut meat');AU.eat();ev('eat',{what:'coconut'});scene.remove(it.g);it.state='gone';const sh=makeItem('shell',handPos(i));sh.state='held';sh.hand=i;P.held[i]=sh;toastMaybe('Coconut meat','Drop the empty shell');return true}}
  if(it.type==='fish'){feed(24,2,'raw fish');AU.eat();ev('eat',{what:'fish'});scene.remove(it.g);it.state='gone';P.held[i]=null;return true}
  return false}
// drinking straight from fresh water (head at the surface)
function tryDrinkWater(){if(P.headDepth<-0.32)return false;const wk=P.waterKind||waterInfo(head.x,head.z).kind;if(!wk)return false;
  if(wk==='ocean'){drink(-6,'salt water');ev('drink',{src:'ocean'});toastMaybe('Salt water!','It makes you thirstier');return true}
  drink(14,'fresh water');AU.drink();ev('drink',{src:wk});return true}
// survival hooks (defined in the game module)
let feed=(f,w,what)=>{},drink=(w,what)=>{};
let toastMaybe=(a,b)=>{};
