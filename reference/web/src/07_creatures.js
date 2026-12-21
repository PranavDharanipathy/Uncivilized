/* ================= canopy cover (shade, shelter from rain and eagles) ================= */
const BG=new Map();blobs.forEach(([p,r])=>{const k=Math.floor(p.x/8)*4096+Math.floor(p.z/8);if(!BG.has(k))BG.set(k,[]);BG.get(k).push([p,r])});
function canopyAbove(p,maxUp=18){let cover=0;const i0=Math.floor(p.x/8),j0=Math.floor(p.z/8);
  for(let i=i0-1;i<=i0+1;i++)for(let j=j0-1;j<=j0+1;j++){const L=BG.get(i*4096+j);if(!L)continue;for(const [c,r] of L){const dy=c.y-p.y;if(dy<0.2||dy>maxUp)continue;const dx=c.x-p.x,dz=c.z-p.z;if(dx*dx+dz*dz<r*r*1.3)cover+=0.45}}
  return Math.min(1,cover)}
let hurt=(amt,cause)=>{};

/* ================= fish: schooling, depth keeping, rheotaxis, flight; undulating swimmers ================= */
function swimMaterial(len){const m=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.35,metalness:0.25});
  m.onBeforeCompile=sh=>{sh.vertexShader=sh.vertexShader.replace('#include <common>','#include <common>\nattribute vec2 aSw;').replace('#include <begin_vertex>',
    `#include <begin_vertex>\nfloat u=clamp(0.5-position.x/${len.toFixed(3)},0.,1.4);transformed.z+=aSw.y*${len.toFixed(3)}*0.16*u*u*sin(aSw.x-u*5.5);`)};return m}
const FISH=[],SCHOOLS=[];
const SPECIES={tetra:{len:0.09,h:0.03,w:0.014,top:0x5c7f86,belly:0xe8eef0,stripe:0x2f6fb0,sp:[0.35,1.6]},cichlid:{len:0.28,h:0.11,w:0.04,top:0x50684a,belly:0xd6d2b8,stripe:0x2a3a28,sp:[0.25,1.3]},
  trout:{len:0.32,h:0.07,w:0.045,top:0x55603e,belly:0xeee4d2,stripe:0xc77a86,sp:[0.4,2.2]},reef:{len:0.16,h:0.08,w:0.025,top:0x2a7ac8,belly:0xffe060,stripe:0x1a2a6a,sp:[0.3,1.5]},snapper:{len:0.42,h:0.14,w:0.06,top:0xc8664a,belly:0xf2d6c8,stripe:0xa84a3a,sp:[0.3,1.8]}};
const FISHMESH={};
for(const [k,sp] of Object.entries(SPECIES)){FISHMESH[k]={geo:fishGeometry(sp.len,sp.h,sp.w,sp.top,sp.belly,sp.stripe),list:[]}}
function addSchool(kind,n,home,where){const sc={kind,home:home.clone(),where,fish:[]};SCHOOLS.push(sc);
  for(let i=0;i<n;i++){const f={kind,sc,p:home.clone().add(new V((R()-0.5)*2,(R()-0.5)*0.4,(R()-0.5)*2)),v:new V(R()-0.5,0,R()-0.5),ph:R()*TAU,amp:0.6,flee:0,alive:true,respawn:0};
    const w=waterInfo(f.p.x,f.p.z);f.p.y=Math.min(f.p.y,w.y-0.3);sc.fish.push(f);FISH.push(f);FISHMESH[kind].list.push(f)}}
// lake, pond, river (trout hold station against the flow), ocean shallows
{const lk=new V(LAKE.x,LAKE.y-1.5,LAKE.z);for(let i=0;i<4;i++)addSchool('tetra',11,lk.clone().add(new V((R()-0.5)*30,0,(R()-0.5)*30)),'lake');for(let i=0;i<3;i++)addSchool('cichlid',4,lk.clone().add(new V((R()-0.5)*26,-1,(R()-0.5)*26)),'lake');
  addSchool('tetra',12,new V(POND.x,POND_Y-1,POND.z),'pond');addSchool('cichlid',3,new V(POND.x+1,POND_Y-1.4,POND.z),'pond');
  for(let k=1;k<RIVER.nodes.length-2;k+=2){const [x,z]=RIVER.nodes[k];addSchool('trout',4,new V(x,RIVER.y[k]-1,z),'river')}
  let made=0;for(let t=0;t<400&&made<7;t++){const a=R()*TAU,x=IC.x+Math.cos(a)*270,z=IC.z+Math.sin(a)*270,h=H(x,z);if(h<-2&&h>-9){addSchool(made%3?'reef':'snapper',made%3?10:3,new V(x,-1.2,z),'ocean');made++}}}
for(const [k,fm] of Object.entries(FISHMESH)){const n=Math.max(1,fm.list.length);const mesh=new THREE.InstancedMesh(fm.geo,swimMaterial(SPECIES[k].len),n);
  mesh.geometry=fm.geo.clone();mesh.geometry.setAttribute('aSw',new THREE.InstancedBufferAttribute(new Float32Array(n*2),2));mesh.frustumCulled=false;mesh.castShadow=false;fm.mesh=mesh;scene.add(mesh)}
const _fa=new V(),_fb=new V(),_fc=new V(),_fw={y:-1e9,kind:'',cur:new V(),fresh:true},_fq=new Q(),_fm=new THREE.Matrix4(),_fx=new V(1,0,0);
function updateFish(dt,monkey,monkeyInWater){
  for(const sc of SCHOOLS){const fs=sc.fish;const near=sc.home.distanceTo(monkey)<140;if(!near)continue;
    for(const f of fs){if(!f.alive){f.respawn-=dt;if(f.respawn<=0){f.alive=true;f.p.copy(sc.home)}continue}
      const sp=SPECIES[f.kind];_fa.set(0,0,0);let cnt=0;_fb.set(0,0,0);_fc.set(0,0,0);
      for(const o of fs){if(o===f||!o.alive)continue;const d=f.p.distanceTo(o.p);if(d<sp.len*8){_fb.add(o.v);_fc.add(o.p);cnt++;if(d<sp.len*2.2)_fa.addScaledVector(_fw.cur.subVectors(f.p,o.p).normalize(),(sp.len*2.2-d)*6)}}
      if(cnt){_fb.divideScalar(cnt).sub(f.v).multiplyScalar(0.8);_fc.divideScalar(cnt).sub(f.p).multiplyScalar(0.6);_fa.add(_fb).add(_fc)}
      _fa.addScaledVector(_fb.subVectors(sc.home,f.p),0.08);_fa.x+=Math.sin(gameTime*0.7+f.ph)*0.3;_fa.z+=Math.cos(gameTime*0.5+f.ph*1.3)*0.3;
      const w=waterInfo(f.p.x,f.p.z,_fw),bed=H(f.p.x,f.p.z);
      if(w.y<-1e8||w.y-bed<0.35){_fa.addScaledVector(_fb.subVectors(sc.home,f.p).normalize(),4);}
      else{const top=w.y-0.15,bot=bed+0.2;if(f.p.y>top)_fa.y-=(f.p.y-top)*12;if(f.p.y<bot)_fa.y+=(bot-f.p.y)*12}
      // rheotaxis: in flowing water, face and swim into the current to hold position
      if(w.kind==='river'){_fa.addScaledVector(w.cur,-0.9)}
      // startle response away from the monkey
      const dm=f.p.distanceTo(monkey);if(dm<(monkeyInWater?2.6:1.2)){f.flee=1.2;_fa.addScaledVector(_fb.subVectors(f.p,monkey).normalize(),9)}f.flee-=dt;
      const vmax=sp.sp[1]*(f.flee>0?1.8:0.6);f.v.addScaledVector(_fa,dt);const s=f.v.length();if(s>vmax)f.v.multiplyScalar(vmax/s);if(s<sp.sp[0])f.v.multiplyScalar(sp.sp[0]/(s||1));
      f.p.addScaledVector(f.v,dt);if(w.kind==='river')f.p.addScaledVector(w.cur,dt*0.85);
      if(w.y>-1e8)f.p.y=clamp(f.p.y,bed+0.12,w.y-0.08);
      f.ph+=dt*(4+s/sp.len*0.9);f.amp=clamp(0.6+s/sp.sp[1]*0.6,0.5,1.3)}}
  for(const fm of Object.values(FISHMESH)){const m=fm.mesh,sw=m.geometry.attributes.aSw;
    fm.list.forEach((f,i)=>{if(!f.alive||f.p.distanceTo(monkey)>150){m.setMatrixAt(i,_fm.makeScale(0,0,0));return}
      _fb.copy(f.v);if(f.p.distanceTo(monkey)<200&&waterInfo(f.p.x,f.p.z,_fw).kind==='river')_fb.addScaledVector(_fw.cur,-0.6);_fb.normalize();_fq.setFromUnitVectors(_fx,_fb);
      _fm.compose(f.p,_fq,_s.set(1,1,1));m.setMatrixAt(i,_fm);sw.setXY(i,f.ph,f.amp)});
    m.instanceMatrix.needsUpdate=true;sw.needsUpdate=true}}
function catchFish(i){limbRoot(i,_root);let best=null,bd=0.55;for(const f of FISH){if(!f.alive)continue;const d=f.p.distanceTo(_root);if(d<bd+SPECIES[f.kind].len*0.5){bd=d;best=f}}
  if(!best)return false;if(Math.random()<(best.flee>0?0.3:0.75)){best.alive=false;best.respawn=60;const it=makeItem('fish',best.p);it.state='held';it.hand=i;P.held[i]=it;AU.splash(1);ev('catch',{kind:best.kind});toastMaybe('Caught a fish!','Use to eat');return true}
  best.flee=2;AU.splash(0.5);return false}

/* ================= birds: flocks that roam, perch on branch tips, scatter ================= */
const birdGeo=(col,wing,beak)=>{const pos=[],cols=[],wf=[],idx=[];const add=(g,color,w)=>{const o=pos.length/3,p=g.attributes.position;const c=new THREE.Color(color);for(let i=0;i<p.count;i++){pos.push(p.getX(i),p.getY(i),p.getZ(i));cols.push(c.r,c.g,c.b);wf.push(w*Math.abs(p.getZ(i)))}g.index.array.forEach(v=>idx.push(o+v))};
  add(new THREE.SphereGeometry(0.1,10,8).scale(1.7,0.8,0.8),col,0);add(new THREE.SphereGeometry(0.06,8,6).translate(0.18,0.05,0),col,0);add(new THREE.ConeGeometry(0.025,0.07,6).rotateZ(-Math.PI/2).translate(0.26,0.04,0),beak,0);
  add(new THREE.PlaneGeometry(0.22,0.12).rotateX(-Math.PI/2).translate(-0.24,0,0),col,0);
  const wl=new THREE.PlaneGeometry(0.16,0.42,1,3).rotateX(-Math.PI/2).translate(0,0.01,0.22);add(wl,wing,1);const wr=new THREE.PlaneGeometry(0.16,0.42,1,3).rotateX(-Math.PI/2).translate(0,0.01,-0.22);add(wr,wing,-1);
  const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(pos,3));g.setAttribute('color',new THREE.Float32BufferAttribute(cols,3));g.setAttribute('wf',new THREE.Float32BufferAttribute(wf,1));g.setIndex(idx);g.computeVertexNormals();return g};
function flapMaterial(){const m=new THREE.MeshStandardMaterial({vertexColors:true,roughness:0.7,side:THREE.DoubleSide});
  m.onBeforeCompile=sh=>{sh.vertexShader=sh.vertexShader.replace('#include <common>','#include <common>\nattribute float wf;attribute float aFlap;').replace('#include <begin_vertex>',
    '#include <begin_vertex>\nfloat s=sign(position.z);float a=aFlap*s;if(wf>0.001){transformed.y=position.y*cos(a)+abs(position.z)*sin(aFlap);transformed.z=s*(abs(position.z)*cos(aFlap));}')};return m}
const BIRDS=[],BTYPES=[{name:'macaw',col:0xd32a1e,wing:0x2a5ad8,beak:0xe8e0c8,n:18,size:1.25,h:[14,30]},{name:'parrot',col:0x3cae3a,wing:0x1f7a2a,beak:0x333333,n:14,size:1,h:[12,26]},{name:'egret',col:0xf4f4f0,wing:0xf0f0ea,beak:0xe8b830,n:8,size:1.7,h:[6,16]},{name:'gull',col:0xeeeeee,wing:0x9aa0a8,beak:0xe8b830,n:10,size:1.4,h:[10,24]}];
const tips=segs.filter(s=>s.kind==='branch'&&s.len>1.5).map(s=>s.b);
for(const T of BTYPES){const g=birdGeo(T.col,T.wing,T.beak);g.setAttribute('aFlap',new THREE.InstancedBufferAttribute(new Float32Array(T.n),1));const m=new THREE.InstancedMesh(g,flapMaterial(),T.n);m.frustumCulled=false;m.castShadow=true;scene.add(m);T.mesh=m;
  const center=T.name==='gull'?new V(IC.x+200,0,IC.z+120):T.name==='egret'?new V(LAKE.x,0,LAKE.z):new V(10+(R()-0.5)*60,0,-6+(R()-0.5)*60);
  for(let i=0;i<T.n;i++){const b={T,i,p:center.clone().add(new V((R()-0.5)*20,T.h[0]+R()*(T.h[1]-T.h[0]),(R()-0.5)*20)),v:new V(R()-0.5,0,R()-0.5).multiplyScalar(4),state:'fly',perch:null,t:R()*20,flap:R()*6,home:center};BIRDS.push(b)}}
const _ba=new V(),_bb=new V(),_bq=new Q(),_bmx=new THREE.Matrix4(),_bx=new V(1,0,0);
function updateBirds(dt,monkey){
  for(const T of BTYPES){const fl=T.mesh.geometry.attributes.aFlap;
    for(let i=0;i<T.n;i++){const b=BIRDS.find(x=>x.T===T&&x.i===i)||null;if(!b)continue;b.t-=dt;
      const dm=b.p.distanceTo(monkey);
      if(b.state==='perch'){b.v.set(0,0,0);if(dm<(T.name==='egret'?8:5)||b.t<0){b.state='fly';b.t=10+R()*20;b.v.set(R()-0.5,1.5,R()-0.5).multiplyScalar(4);if(dm<6){AU.flutter(clamp((b.p.x-P.x.x)*0.2,-0.8,0.8));AU.tone(1500+R()*800,0.12,'sawtooth',0.04,900,0,0);ev('birds_scatter')}}
        fl.setX(i,0.9);}
      else{ // flocking around a slowly roaming centre
        if(T.name!=='gull'&&T.name!=='egret')b.home.set(10+Math.sin(gameTime*0.013+T.n)*80,0,-6+Math.cos(gameTime*0.011+T.n)*70);
        _ba.subVectors(b.home,b.p);_ba.y=0;const alt=T.h[0]+(T.h[1]-T.h[0])*0.5+H(b.p.x,b.p.z)*0.6;_ba.y=(alt-b.p.y)*0.6;_ba.multiplyScalar(0.05);
        for(const o of BIRDS){if(o.T!==T||o===b||o.state!=='fly')continue;const d=o.p.distanceTo(b.p);if(d<3)_ba.addScaledVector(_bb.subVectors(b.p,o.p),(3-d)*0.6);else if(d<12)_ba.addScaledVector(o.v,0.02)}
        if(dm<4)_ba.addScaledVector(_bb.subVectors(b.p,monkey).normalize(),6);
        b.v.addScaledVector(_ba,dt*2);const sp=b.v.length(),vmax=T.name==='egret'?5:7;if(sp>vmax)b.v.multiplyScalar(vmax/sp);if(sp<3)b.v.multiplyScalar(3/(sp||1));
        b.p.addScaledVector(b.v,dt);const gy=H(b.p.x,b.p.z);if(b.p.y<gy+3)b.v.y+=dt*8;
        const glide=T.name==='gull'||T.name==='egret'?0.6:0.15;b.flap+=dt*(T.name==='egret'?7:14);fl.setX(i,Math.sin(b.flap)*0.9*(Math.sin(b.flap*0.13+i)>-glide?1:0.05)+0.1);
        if(b.t<0&&T.name!=='gull'){ // go perch: a branch tip (forest birds) or a shallow bank (egrets)
          if(T.name==='egret'){const a=R()*TAU;b.perch=new V(LAKE.x+Math.cos(a)*(LAKE.r-1),LAKE.y+0.02,LAKE.z+Math.sin(a)*(LAKE.r-1))}else{const tp=tips[(R()*tips.length)|0];if(tp&&tp.distanceTo(b.p)<60)b.perch=tp.clone().add(new V(0,0.12,0))}
          b.t=6+R()*8;if(b.perch)b.state='land'}}
      if(b.state==='land'){_ba.subVectors(b.perch,b.p);const d=_ba.length();b.v.lerp(_ba.normalize().multiplyScalar(Math.min(6,d*2+0.5)),dt*3);b.p.addScaledVector(b.v,dt);b.flap+=dt*16;fl.setX(i,Math.sin(b.flap)*0.8);if(d<0.15){b.state='perch';b.p.copy(b.perch);b.t=8+R()*25}}
      _bb.copy(b.v);if(_bb.lengthSq()<1e-4)_bb.set(Math.cos(b.i),0,Math.sin(b.i));_bb.normalize();_bq.setFromUnitVectors(_bx,_bb);_bmx.compose(b.p,_bq,_s.setScalar(T.size));T.mesh.setMatrixAt(i,_bmx)}
    T.mesh.instanceMatrix.needsUpdate=true;fl.needsUpdate=true}}

/* ================= butterflies (day) & fireflies (night) ================= */
const FLIES=(()=>{const n=90,g=new THREE.BufferGeometry(),p=new Float32Array(n*3),c=new Float32Array(n*3);g.setAttribute('position',new THREE.BufferAttribute(p,3));g.setAttribute('color',new THREE.BufferAttribute(c,3));
  const tex=ctex(32,32,(cx,w,h)=>{const gr=cx.createRadialGradient(16,16,0,16,16,16);gr.addColorStop(0,'rgba(255,255,255,1)');gr.addColorStop(0.3,'rgba(255,255,255,.6)');gr.addColorStop(1,'rgba(255,255,255,0)');cx.fillStyle=gr;cx.fillRect(0,0,w,h)});
  const m=new THREE.Points(g,new THREE.PointsMaterial({map:tex,size:0.12,vertexColors:true,transparent:true,depthWrite:false,blending:THREE.AdditiveBlending}));m.frustumCulled=false;scene.add(m);
  const F=[];for(let i=0;i<n;i++)F.push({o:new V((R()-0.5)*30,0.3+R()*2.5,(R()-0.5)*30),ph:R()*TAU});
  return{update(t,cam,night){for(let i=0;i<n;i++){const f=F[i];const x=cam.x+f.o.x+Math.sin(t*0.3+f.ph)*1.5,z=cam.z+f.o.z+Math.cos(t*0.25+f.ph)*1.5;const y=H(x,z)+f.o.y+Math.sin(t*0.9+f.ph)*0.3;p[i*3]=x;p[i*3+1]=y;p[i*3+2]=z;
    const blink=night>0.5?Math.max(0,Math.sin(t*2.2+f.ph*7))**6:0;c[i*3]=0.7*blink;c[i*3+1]=1*blink;c[i*3+2]=0.3*blink}g.attributes.position.needsUpdate=true;g.attributes.color.needsUpdate=true;m.visible=night>0.3}}})();

/* ================= predators ================= */
const PRED={on:false,list:[]};
function catMesh(){const g=new THREE.Group(),fur=new THREE.MeshStandardMaterial({map:spotTex,roughness:0.9});const dark=new THREE.MeshStandardMaterial({color:C(0x2a1a0c),roughness:0.9});
  const body=new THREE.Mesh(new THREE.SphereGeometry(0.5,16,10).scale(1.6,0.62,0.62),fur);body.position.y=0.72;g.add(body);
  const headM=new THREE.Mesh(new THREE.SphereGeometry(0.2,14,10).scale(1.15,0.95,1),fur);headM.position.set(0.88,0.86,0);g.add(headM);
  [[-1],[1]].forEach(([s])=>{const e=new THREE.Mesh(new THREE.ConeGeometry(0.06,0.1,6),fur);e.position.set(0.86,1.04,s*0.11);g.add(e)});
  const eye=new THREE.MeshBasicMaterial({color:0xe8d060});[-1,1].forEach(s=>{const e=new THREE.Mesh(new THREE.SphereGeometry(0.025,6,4),eye);e.position.set(1.07,0.9,s*0.08);g.add(e)});
  const legs=[];[[0.5,1],[0.5,-1],[-0.5,1],[-0.5,-1]].forEach(([x,s])=>{const l=new THREE.Group();l.position.set(x,0.62,s*0.2);const m=new THREE.Mesh(new THREE.CylinderGeometry(0.07,0.06,0.62,8).translate(0,-0.31,0),fur);l.add(m);g.add(l);legs.push(l)});
  const tail=[];let parent=g,off=new V(-0.78,0.78,0);for(let i=0;i<5;i++){const t=new THREE.Group();t.position.copy(off);const m=new THREE.Mesh(new THREE.CylinderGeometry(0.035,0.04,0.2,6).rotateZ(Math.PI/2).translate(-0.1,0,0),i===4?dark:fur);t.add(m);parent.add(t);tail.push(t);parent=t;off=new V(-0.2,0,0)}
  g.traverse(o=>{if(o.isMesh)o.castShadow=true});g.userData={legs,tail,headM};return g}
function eagleMesh(){const g=new THREE.Group(),dark=new THREE.MeshStandardMaterial({color:C(0x3a3a40),roughness:0.8,side:THREE.DoubleSide}),pale=new THREE.MeshStandardMaterial({color:C(0xd8d8d0),roughness:0.8});
  const b=new THREE.Mesh(new THREE.SphereGeometry(0.22,12,8).scale(2,0.9,1),pale);g.add(b);const hd=new THREE.Mesh(new THREE.SphereGeometry(0.13,10,8),new THREE.MeshStandardMaterial({color:C(0x9a9a98)}));hd.position.x=0.42;g.add(hd);
  const bk=new THREE.Mesh(new THREE.ConeGeometry(0.04,0.12,6).rotateZ(-Math.PI/2),new THREE.MeshStandardMaterial({color:0x222222}));bk.position.set(0.56,-0.02,0);g.add(bk);
  const wings=[];[-1,1].forEach(s=>{const w=new THREE.Group();const m=new THREE.Mesh(new THREE.PlaneGeometry(0.5,1.05).rotateX(-Math.PI/2).translate(0,0,s*0.55),dark);w.add(m);g.add(w);wings.push(w)});
  const tl=new THREE.Mesh(new THREE.PlaneGeometry(0.4,0.3).rotateX(-Math.PI/2).translate(-0.55,0,0),dark);g.add(tl);g.traverse(o=>{if(o.isMesh)o.castShadow=true});g.userData={wings};return g}
function crocMesh(){const g=new THREE.Group(),sk=new THREE.MeshStandardMaterial({map:scaleTex,roughness:0.85});
  const b=new THREE.Mesh(new THREE.SphereGeometry(0.4,14,8).scale(3,0.55,0.9),sk);g.add(b);const s=new THREE.Mesh(new THREE.BoxGeometry(0.9,0.16,0.3),sk);s.position.set(1.5,0.02,0);g.add(s);
  const jaw=new THREE.Mesh(new THREE.BoxGeometry(0.85,0.08,0.28),sk);jaw.position.set(1.48,-0.1,0);g.add(jaw);
  [-1,1].forEach(z=>{const e=new THREE.Mesh(new THREE.SphereGeometry(0.06,8,6),sk);e.position.set(1.12,0.18,z*0.12);g.add(e);const pu=new THREE.Mesh(new THREE.SphereGeometry(0.025,6,4),new THREE.MeshBasicMaterial({color:0xd8c040}));pu.position.set(1.16,0.2,z*0.12);g.add(pu)});
  const tail=new THREE.Mesh(new THREE.ConeGeometry(0.22,1.8,8).rotateZ(Math.PI/2),sk);tail.position.set(-2,0,0);g.add(tail);g.traverse(o=>{if(o.isMesh)o.castShadow=true});g.userData={jaw,tail};return g}
function makePredators(){PRED.list.forEach(p=>scene.remove(p.g));PRED.list=[];
  const far=(r)=>{for(let t=0;t<200;t++){const a=R()*TAU,x=P.x.x+Math.cos(a)*r,z=P.x.z+Math.sin(a)*r,h=H(x,z);const w=waterInfo(x,z);if(h>2.5&&w.y<h-0.3)return new V(x,h,z)}return new V(P.x.x+r,H(P.x.x+r,P.x.z),P.x.z)};
  const jag={kind:'jaguar',g:catMesh(),p:far(85),v:new V(),state:'roam',t:0,cool:0,target:new V(),ph:0,yaw:0,climbY:0};
  const eagle={kind:'eagle',g:eagleMesh(),p:P.x.clone().add(new V(40,45,0)),v:new V(),state:'circle',t:0,cool:0,exposure:0,ang:0};
  const croc={kind:'croc',g:crocMesh(),p:new V(LAKE.x+12,LAKE.y-0.05,LAKE.z-8),v:new V(),state:'lurk',t:0,cool:0,yaw:0};
  PRED.list.push(jag,eagle,croc);PRED.list.forEach(p=>{scene.add(p.g);p.g.position.copy(p.p)});PRED.on=true}
function hidePredators(){PRED.list.forEach(p=>scene.remove(p.g));PRED.list=[];PRED.on=false}
const _pa=new V(),_pb=new V();
function updatePredators(dt){if(!PRED.on)return;const mk=P.x,mh=mk.y-H(mk.x,mk.z),night=TOD.night;
  for(const pr of PRED.list){pr.t-=dt;pr.cool-=dt;
    // anything you throw that hits hard scares a predator off
    for(const it of ITEMS){if(it.state!=='free'||it.v.length()<5)continue;if(it.p.distanceTo(pr.p)<(pr.kind==='croc'?1.2:0.9)){pr.state='flee';pr.t=12;pr.cool=14;it.v.multiplyScalar(-0.3);ev('predator_hit',{kind:pr.kind});AU.growl(0);toastMaybe('Direct hit!','It backs off')}}
    if(pr.kind==='jaguar'){
      const d=_pa.subVectors(mk,pr.p).setY(0).length();const low=mh<3.6&&!P.inWater;const active=0.35+night*0.65;
      if(pr.state==='roam'){if(pr.t<0){pr.t=8+R()*10;const a=R()*TAU;pr.target.set(pr.p.x+Math.cos(a)*30,0,pr.p.z+Math.sin(a)*30)}
        _pa.subVectors(pr.target,pr.p).setY(0);if(_pa.length()>1)pr.v.lerp(_pa.normalize().multiplyScalar(1.6),dt*2);
        if(d<34*active&&low&&pr.cool<=0){pr.state='stalk';AU.growl(0);ev('predator',{kind:'jaguar',state:'stalk'});toastMaybe('You hear a low growl…','Get up a tree!')}
        if(d>160){pr.p.copy(mk).add(_pb.set(120,0,0).applyAxisAngle(up,R()*TAU));pr.p.y=H(pr.p.x,pr.p.z)}}
      else if(pr.state==='stalk'){_pa.subVectors(mk,pr.p).setY(0).normalize();pr.v.lerp(_pa.multiplyScalar(2.3),dt*2);if(d<11)pr.state='charge';if(!low&&d<16){pr.state='wait';pr.t=10}if(d>50)pr.state='roam'}
      else if(pr.state==='charge'){_pa.copy(mk).addScaledVector(P.v,0.3).sub(pr.p).setY(0).normalize();pr.v.lerp(_pa.multiplyScalar(10.5),dt*4);
        if(d<1.5&&mh<3.9&&!P.inWater){hurt(34,'a jaguar');_pb.subVectors(mk,pr.p).setY(0).normalize();P.v.addScaledVector(_pb,4).add(_pa.set(0,2,0));pr.state='flee';pr.t=7;pr.cool=20;AU.growl(0);ev('attack',{kind:'jaguar'})}
        else if(!low){pr.state='wait';pr.t=10}}
      else if(pr.state==='wait'){pr.v.multiplyScalar(Math.exp(-dt*3));if(low&&d<14)pr.state='charge';if(pr.t<0){pr.state='roam';pr.cool=20}}
      else if(pr.state==='flee'){_pa.subVectors(pr.p,mk).setY(0).normalize();pr.v.lerp(_pa.multiplyScalar(7),dt*3);if(pr.t<0)pr.state='roam'}
      // ground following, swimming is slow, can't enter deep water
      pr.p.addScaledVector(pr.v,dt);const w=waterInfo(pr.p.x,pr.p.z),gy=H(pr.p.x,pr.p.z);if(w.y>gy+0.8){pr.p.addScaledVector(pr.v,-dt*1.2);pr.v.multiplyScalar(-0.3)}pr.p.y=gy;
      // leap up a trunk a little way when you are just out of reach
      const sp=pr.v.length();pr.ph+=dt*sp*2.4;if(sp>0.2)pr.yaw=Math.atan2(-pr.v.z,pr.v.x);
      pr.g.position.copy(pr.p);pr.g.rotation.set(0,pr.yaw,0);const u=pr.g.userData;u.legs.forEach((l,i)=>l.rotation.z=Math.sin(pr.ph+(i%2?Math.PI:0)+(i>1?0.6:0))*Math.min(0.9,sp*0.15));
      u.tail.forEach((t,i)=>{t.rotation.y=Math.sin(gameTime*2+i)*0.25;t.rotation.z=i===0?0.5:-0.15});u.headM.position.y=pr.state==='stalk'?0.7:0.86;pr.g.position.y-=pr.state==='stalk'?0.15:0}
    else if(pr.kind==='eagle'){
      const exposed=TOD.night<0.5&&!P.inWater&&canopyAbove(mk,25)<0.25&&mh>0.5||TOD.night<0.5&&mh>14;
      if(pr.state==='circle'){pr.ang+=dt*0.25;pr.p.lerp(_pa.set(mk.x+Math.cos(pr.ang)*35,Math.max(mk.y,H(mk.x,mk.z))+42,mk.z+Math.sin(pr.ang)*35),dt*0.8);pr.v.set(-Math.sin(pr.ang),0,Math.cos(pr.ang));
        pr.exposure=exposed&&pr.cool<=0?pr.exposure+dt:Math.max(0,pr.exposure-dt*2);if(pr.exposure>7){pr.state='dive';AU.screech(0);ev('predator',{kind:'eagle',state:'dive'});toastMaybe('A shadow overhead!','Duck under the leaves!')}}
      else if(pr.state==='dive'){_pa.copy(mk).add(_pb.set(0,0.3,0)).sub(pr.p);const d=_pa.length();pr.v.lerp(_pa.normalize().multiplyScalar(21),dt*3);pr.p.addScaledVector(pr.v,dt);
        if(canopyAbove(mk,25)>0.4&&d<14){pr.state='climb';pr.t=5;ev('predator',{kind:'eagle',state:'abort'})}
        if(d<1.3){hurt(24,'a harpy eagle');P.v.add(_pb.set(pr.v.x*0.3,3,pr.v.z*0.3));pr.state='climb';pr.t=6;pr.cool=40;AU.screech(0);ev('attack',{kind:'eagle'})}}
      else{pr.v.lerp(_pa.set(pr.v.x,6,pr.v.z),dt);pr.p.addScaledVector(pr.v,dt);if(pr.t<0){pr.state='circle';pr.exposure=0}}
      pr.g.position.copy(pr.p);_pb.copy(pr.v).normalize();if(_pb.lengthSq()>0.1){_qa.setFromUnitVectors(_bx,_pb);pr.g.quaternion.copy(_qa)}
      const fl=pr.state==='dive'?0.6:Math.sin(gameTime*3)*0.25;pr.g.userData.wings.forEach((w,i)=>w.rotation.x=(i?1:-1)*fl)}
    else if(pr.kind==='croc'){
      const inLake=Math.hypot(mk.x-LAKE.x,mk.z-LAKE.z)<LAKE.r+2.5,d=pr.p.distanceTo(mk),near=inLake&&(P.inWater||mh<0.8);
      if(pr.state==='lurk'){if(pr.t<0){pr.t=10;const a=R()*TAU;pr.v.set(Math.cos(a),0,Math.sin(a)).multiplyScalar(0.3)}if(near&&pr.cool<=0&&d<28){pr.state='approach';ev('predator',{kind:'croc',state:'approach'})}}
      else if(pr.state==='approach'){_pa.subVectors(mk,pr.p).setY(0).normalize();pr.v.lerp(_pa.multiplyScalar(2.4),dt);if(d<4.5)pr.state='lunge';if(!near)pr.state='lurk'}
      else if(pr.state==='lunge'){_pa.subVectors(mk,pr.p).setY(0).normalize();pr.v.lerp(_pa.multiplyScalar(7.5),dt*5);if(d<1.6){hurt(45,'a crocodile');P.v.add(_pb.set(0,-2.5,0));pr.state='flee';pr.t=10;pr.cool=25;AU.croc();ev('attack',{kind:'croc'})}if(pr.t<-3)pr.state='lurk'}
      else if(pr.state==='flee'){pr.v.multiplyScalar(Math.exp(-dt));if(pr.t<0)pr.state='lurk'}
      pr.p.addScaledVector(pr.v,dt);const lp=Math.hypot(pr.p.x-LAKE.x,pr.p.z-LAKE.z);if(lp>LAKE.r-2){pr.p.x=LAKE.x+(pr.p.x-LAKE.x)*(LAKE.r-2)/lp;pr.p.z=LAKE.z+(pr.p.z-LAKE.z)*(LAKE.r-2)/lp;pr.v.multiplyScalar(-0.2)}
      pr.p.y=LAKE.y-(pr.state==='lurk'?0.18:0.1);if(pr.v.lengthSq()>0.01)pr.yaw=Math.atan2(-pr.v.z,pr.v.x);pr.g.position.copy(pr.p);pr.g.rotation.set(0,pr.yaw,0);
      pr.g.userData.jaw.rotation.z=pr.state==='lunge'?-0.5:0;pr.g.userData.tail.rotation.y=Math.sin(gameTime*1.5)*0.3}}}
