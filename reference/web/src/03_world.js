/* ================= world: climbable segments (trunks, branches, vines, palms, stems) ================= */
const segs=[];const blobs=[];
function mkSeg(a,b,r,kind){const ab=b.clone().sub(a),len=ab.length();
  const s={id:segs.length,a,b,r,cr:r*0.86,kind,ab,len,len2:len*len,c:a.clone().add(b).multiplyScalar(0.5),rad:len/2+r,vert:Math.abs(ab.y/len)>0.72,next:null,prev:null,hard:kind!=='vine'&&kind!=='stem'};segs.push(s);return s}
function trunk(x,z,h,r,lx=0,lz=0){const base=new V(x,H(x,z)-0.35,z);
  const mid=base.clone().add(new V(lx*h*0.5,h*0.5,lz*h*0.5)),top=mid.clone().add(new V(lx*h*0.55,h*0.5,lz*h*0.55));
  const s1=mkSeg(base,mid,r,'trunk'),s2=mkSeg(mid,top,r*0.72,'trunk');s1.next=s2;s2.prev=s1;
  const T={base,mid,top,s1,s2,h,r,at(y){return y<h*0.5?base.clone().lerp(mid,y/(h*0.5)):mid.clone().lerp(top,(y-h*0.5)/(h*0.5))},atAbs(Y){return T.at(Y-base.y)}};return T}
function branch(p,az,len,slope,r){const dir=new V(Math.cos(az),slope,Math.sin(az)).normalize();return mkSeg(p.clone(),p.clone().addScaledVector(dir,len),r,'branch')}
function vine(top,len){const bot=top.clone();bot.y-=len;return mkSeg(bot,top.clone(),0.05,'vine')}
function crown(T,n,spread){for(let k=0;k<n;k++)blobs.push([T.top.clone().add(new V((R()-0.5)*spread,R()*1.6-0.2,(R()-0.5)*spread)),1.7+R()*1.4])}
function decoBranches(T,fromY,n){let az=R()*TAU;for(let i=0;i<n;i++){az+=2.3+R()*0.7;const y=fromY+(T.h-fromY-1)*(i/n)+R();const s=branch(T.at(y),az,2.2+R()*2.6,0.15+R()*0.35,0.1+R()*0.05);blobs.push([s.b.clone().add(new V(0,0.6,0)),1.2+R()*1])}}
function jungleTree(x,z,h,r){const T=trunk(x,z,h,r,(R()-0.5)*0.12,(R()-0.5)*0.12);const nb=5+(R()*4|0);let az=R()*TAU;
  for(let i=0;i<nb;i++){const y=3+(h-4.5)*(i/nb)+R()*0.8;az+=2.4+(R()-0.5)*0.6;
    const len=(3.2+R()*3.4)*(1-0.35*i/nb),s=branch(T.at(y),az,len,0.05+R()*0.4,0.1+R()*0.07);
    if(R()<0.6){const a2=az+(R()<0.5?-1:1)*(0.4+R()*0.5);const s2=branch(s.b,a2,1.4+R()*2,0.25+R()*0.3,0.07+R()*0.03);blobs.push([s2.b.clone().add(new V(0,0.7,0)),1.1+R()*0.9])}
    blobs.push([s.b.clone().add(new V(0,0.8,0)),1.2+R()*1.1]);
    if(R()<0.22){const p=s.a.clone().lerp(s.b,0.55+R()*0.35),len2=Math.min(3+R()*5,p.y-H(p.x,p.z)-1.3);if(len2>1.5)vine(p,len2)}}
  crown(T,3,2.6);return T}

// ---- authored: Training grove ----
const TR={};
TR.T1=trunk(0,-6,13,0.45);TR.B1=branch(TR.T1.at(5),0,4.3,0.0,0.15);TR.B1.name='B1';
decoBranches(TR.T1,7.5,4);crown(TR.T1,4,3);blobs.push([TR.B1.b.clone().add(new V(0.3,0.9,0)),1.0]);
TR.T2=trunk(9.6,-6,14,0.45);TR.B2=branch(TR.T2.at(9.2),Math.PI,3.7,0.0,0.16);
{const t=(9.6-6.6)/3.7;const p=TR.B2.a.clone().lerp(TR.B2.b,t);TR.V1=vine(p,p.y-(H(6.6,-6)+1.6));TR.V1.name='V1'}
decoBranches(TR.T2,10.5,3);crown(TR.T2,4,3);
// ---- authored: Big Tree ----
const BIG=trunk(-15,-14,22,1.0);decoBranches(BIG,9,7);crown(BIG,6,5);
{const s=branch(BIG.at(12),0.8,4,0.05,0.18);vine(s.a.clone().lerp(s.b,0.8),7)}
// ---- authored: Canopy course ----
const CR={trees:[],bars:[]};
const YB=H(18,-6)+6.2;
{const xs=[18,23.4,29.3,35.9,45.1,52.5],ZB=-6+0.95;CR.z=ZB;
  xs.forEach((x,i)=>{const T=trunk(x,-6,12.5,0.42);CR.trees.push(T);const p=T.atAbs(YB+0.35);
    const bar=mkSeg(new V(x-2.2,YB,ZB),new V(x+2.2,YB,ZB),0.15,'branch');bar.name='C'+i;CR.bars.push(bar);
    mkSeg(p,new V(x,YB+0.12,ZB),0.13,'branch');decoBranches(T,YB-H(x,-6)+2.5,3);crown(T,3,3)});
  const beam=mkSeg(CR.trees[3].atAbs(YB+4.2),CR.trees[4].atAbs(YB+4.2),0.17,'branch');
  const vt=beam.a.clone().lerp(beam.b,(40.5-35.9)/(45.1-35.9));vt.z=ZB;CR.vine=vine(vt,6.4);CR.vine.name='CV';
  CR.rings=[21.7,27.35,33.6,40.5,49.9].map((x,i)=>new V(x,i===3?YB-0.4:YB-0.9,ZB));CR.finish=CR.bars[5];}
// ---- authored: Vine Swing over the pond ----
const VS={vines:[]};
{const xs=[-25,-22.2,-19.2,-16,-12.6,-9,-5.2],ZP=12,top=POND_Y+11.5;
  xs.forEach((x,i)=>{const T=trunk(x+0.6,ZP+3.2,15,0.36);const p=T.atAbs(top+0.3);const b=mkSeg(p,new V(x,top,ZP),0.12,'branch');
    blobs.push([b.b.clone().add(new V(0,1.1,0)),1.3]);crown(T,2,2.6);const v=vine(new V(x,top,ZP),6.2);v.name='S'+i;VS.vines.push(v)});VS.finish=VS.vines[xs.length-1];}
// ---- authored: Jungle Skills yard (food, rock, bar) ----
const JS={};
{const gy=(x,z)=>H(x,z);
  JS.barY=gy(-19,-2.8)+1.95;
  const p1=trunk(-19,-4.2,2.4,0.09),p2=trunk(-19,-1.4,2.4,0.09);p1.s1.kind=p2.s1.kind=p1.s2.kind=p2.s2.kind='post';
  JS.bar=mkSeg(new V(-19,JS.barY,-4.2),new V(-19,JS.barY,-1.4),0.05,'branch');JS.bar.name='BAR';
  JS.rock=new V(-24,gy(-24,5)+0.45,5);JS.palmXZ=[-31,4];JS.bananaXZ=[-27,-2];JS.spawn=new V(-22,gy(-22,-1)+0.5,-1);}

/* ================= coconut palms ================= */
const PALMS=[];
function palm(x,z,h,lean,az){const base=new V(x,H(x,z)-0.3,z);const pts=[base];const dir=new V(Math.cos(az),0,Math.sin(az));
  const n=6;for(let i=1;i<=n;i++){const t=i/n;const p=base.clone().addScaledVector(dir,lean*h*t*t).add(new V(0,h*t,0));pts.push(p)}
  const chain=[];for(let i=0;i<n;i++){const s=mkSeg(pts[i],pts[i+1],0.2-0.06*i/n,'palm');s.vert=true;if(chain.length){chain[chain.length-1].next=s;s.prev=chain[chain.length-1]}chain.push(s)}
  const top=pts[n].clone();const P={top,chain,h,az,slots:[],x,z};
  const k=3+(R()*4|0);for(let i=0;i<k;i++){const a=i/k*TAU+R()*0.6;P.slots.push(top.clone().add(new V(Math.cos(a)*0.24,-0.28-R()*0.18,Math.sin(a)*0.24)))}
  PALMS.push(P);return P}
// Jungle Skills palm (fixed), beaches, lake shore
palm(JS.palmXZ[0],JS.palmXZ[1],9.5,0.12,0.4);
{let tries=0,placed=0;while(placed<70&&tries<6000){tries++;const a=R()*TAU,rr=170+R()*120,x=IC.x+Math.cos(a)*rr,z=IC.z+Math.sin(a)*rr,h=H(x,z);
  if(h<0.9||h>4.2||landMask(x,z).land>0.85)continue;const n=Hn(x,z,new V());if(n.y<0.9)continue;if(waterInfo(x,z).kind==='river')continue;
  const out=Math.atan2(z-IC.z,x-IC.x);palm(x,z,8+R()*6,0.18+R()*0.22,out+(R()-0.5)*0.8);placed++}
  for(let i=0;i<12;i++){const a=i/12*TAU+R()*0.3,x=LAKE.x+Math.cos(a)*(LAKE.r+4+R()*5),z=LAKE.z+Math.sin(a)*(LAKE.r+4+R()*5);if(H(x,z)<LAKE.y+0.4)continue;palm(x,z,7+R()*5,0.2+R()*0.15,a)}}

/* ================= banana plants (Musa): pseudostem, paddle leaves, hanging bunch ================= */
const BPLANTS=[];
function bananaPlant(x,z,h){const base=new V(x,H(x,z)-0.05,z),top=base.clone().add(new V(0,h,0));
  const stem=mkSeg(base,top,0.13,'stem');const az=R()*TAU,dir=new V(Math.cos(az),0,Math.sin(az));
  // peduncle bends out of the top and hangs the bunch down
  const bunchTop=top.clone().addScaledVector(dir,0.45).add(new V(0,-0.25,0));const hands=5+(R()*3|0),bLen=0.16*hands+0.2;
  const bunchBot=bunchTop.clone().add(new V(0,-bLen,0));
  const B={x,z,base,top,stem,dir,az,bunchTop,bunchBot,hands,fingers:[],ripe:0.35+R()*0.65,leaves:[]};
  for(let hd=0;hd<hands;hd++){const y=bunchTop.y-0.12-hd*0.16,n=11+(R()*4|0),arc=1.5+R()*0.6,a0=R()*TAU;
    for(let f=0;f<n;f++){const a=a0+(f/(n-1)-0.5)*arc+hd*2.1;B.fingers.push({p:new V(bunchTop.x+Math.cos(a)*0.11,y,bunchTop.z+Math.sin(a)*0.11),a,taken:false,ripe:clamp(B.ripe+(R()-0.5)*0.15-hd*0.04,0,1)})}}
  for(let i=0;i<8;i++)B.leaves.push({a:i/8*TAU+R()*0.5,tilt:0.35+R()*0.5+(i%2)*0.2,len:1.6+R()*0.9});
  BPLANTS.push(B);return B}
bananaPlant(JS.bananaXZ[0],JS.bananaXZ[1],2.35);
{let tries=0,placed=0;while(placed<55&&tries<8000){tries++;const x=IC.x+(R()-0.5)*420,z=IC.z+(R()-0.5)*380,h=H(x,z);
  if(h<3||h>30||inGrove(x,z,3))continue;const n=Hn(x,z,new V());if(n.y<0.9)continue;const w=waterInfo(x,z);if(w.y>h-0.2)continue;
  const near=riverQuery(x,z),ld=Math.hypot(x-LAKE.x,z-LAKE.z);if(!((near&&near.d<30)||ld<LAKE.r+35||R()<0.35))continue;
  bananaPlant(x,z,2.4+R()*0.8);placed++}}

/* ================= boulders (climbable rock) ================= */
const BOULDERS=[];
function boulder(x,z,r,sink=0.42){const c=new V(x,H(x,z)+r*sink,z);BOULDERS.push({c,r,cr:r*0.93});return c}
boulder(JS.rock.x,JS.rock.z,1.1,0.4);
{let n=0,t=0;while(n<190&&t<9000){t++;const x=IC.x+(R()-0.5)*560,z=IC.z+(R()-0.5)*560,h=H(x,z);if(h<-1||inGrove(x,z,6))continue;
  const mtn=z<-90,rq=riverQuery(x,z),bank=rq&&rq.d<rq.w+8&&rq.d>rq.w-1,beach=h<3&&h>-0.5,lake=Math.abs(Math.hypot(x-LAKE.x,z-LAKE.z)-LAKE.r-2)<5;
  if(!(mtn&&R()<0.7||bank||beach&&R()<0.25||lake||R()<0.05))continue;
  boulder(x,z,(bank||lake?0.7:0.9)+R()*R()*(mtn?3.8:2.2));n++}}

/* ================= procedural jungle ================= */
{const cap=S.quality==='high'?320:200;let count=0;
  // dense grove around the courses (as before)
  const SP=8.2;for(let gx=-10;gx<=10;gx++)for(let gz=-9;gz<=7;gz++){const x=gx*SP+10+(R()-0.5)*4,z=gz*SP-6+(R()-0.5)*4;
    if((x>-28.5&&x<62.5&&z>-26.5&&z<8.5)||(x>-33&&x<1&&z>5&&z<22)||(x>-36&&x<-14&&z>-9&&z<9)||Math.hypot(x-POND.x,z-POND.z)<POND.r+2||R()<0.1)continue;
    if(H(x,z)<2.5)continue;jungleTree(x,z,11+R()*10,0.32+R()*0.3);count++}
  let tries=0;while(count<cap&&tries<20000){tries++;const x=IC.x+(R()-0.5)*500,z=IC.z+(R()-0.5)*480,h=H(x,z);
    if(h<3.2||h>46||inGrove(x,z,12))continue;if(fbm(x*0.012+70,z*0.012,3)<-0.12)continue;const nn=Hn(x,z,new V());if(nn.y<0.86)continue;
    const w=waterInfo(x,z);if(w.y>h-0.5)continue;const rq=riverQuery(x,z);if(rq&&rq.d<rq.w+3)continue;if(Math.hypot(x-LAKE.x,z-LAKE.z)<LAKE.r+5)continue;
    let ok=true;for(const b of BOULDERS)if(Math.abs(b.c.x-x)<b.r+1&&Math.abs(b.c.z-z)<b.r+1){ok=false;break}if(!ok)continue;
    jungleTree(x,z,10+R()*12,0.3+R()*0.32);count++}}

/* ================= spatial hash for segments ================= */
const SG=new Map(),GS=8;let stamp=1;
function hashSeg(s){s.st=0;const e=s.kind==='vine'?s.len:0;   // a vine is a rope: hash its whole swing envelope around the top
  const x0=Math.floor((Math.min(s.a.x,s.b.x)-s.r-e)/GS),x1=Math.floor((Math.max(s.a.x,s.b.x)+s.r+e)/GS),z0=Math.floor((Math.min(s.a.z,s.b.z)-s.r-e)/GS),z1=Math.floor((Math.max(s.a.z,s.b.z)+s.r+e)/GS);
  for(let i=x0;i<=x1;i++)for(let j=z0;j<=z1;j++){const k=i*4096+j;if(!SG.has(k))SG.set(k,[]);SG.get(k).push(s)}}
segs.forEach(hashSeg);
const qbuf=[];
function query(p,r){qbuf.length=0;stamp++;const x0=Math.floor((p.x-r)/GS),x1=Math.floor((p.x+r)/GS),z0=Math.floor((p.z-r)/GS),z1=Math.floor((p.z+r)/GS);
  for(let i=x0;i<=x1;i++)for(let j=z0;j<=z1;j++){const L=SG.get(i*4096+j);if(!L)continue;for(const s of L)if(s.st!==stamp){s.st=stamp;qbuf.push(s)}}return qbuf}
function boulderNear(p,r,out){out.length=0;for(const b of BOULDERS){const dx=b.c.x-p.x,dz=b.c.z-p.z,m=b.r*1.14+r;if(dx*dx+dz*dz<m*m)out.push(b)}return out}
/* exact boulder shape: the rendered rock is a noise-displaced sphere; its radius in any direction is the same function the mesh was built from,
   so collisions, standing and grabbing use the surface you see (flat facets sit <=0.8% inside it) */
const _bu=new V(),_bt=new V(),_bq1=new V(),_bq2=new V(),_bq3=new V();
function boulderRad(b,dir){if(!b.qi)return b.r;_bu.copy(dir).applyQuaternion(b.qi);return b.r*(1+fbm(_bu.x*1.6+3,_bu.y*1.6+_bu.z*1.3,3)*0.13)*0.994}
// signed distance from p to the rock surface (+ outside) and the outward surface normal
function boulderSD(b,p,outN){_bt.subVectors(p,b.c);const d=_bt.length()||1e-6;_bt.divideScalar(d);const R0=boulderRad(b,_bt);
  _bq1.set(0,1,0);if(Math.abs(_bt.y)>0.9)_bq1.set(1,0,0);_bq1.addScaledVector(_bt,-_bq1.dot(_bt)).normalize();_bq2.crossVectors(_bt,_bq1);
  const eps=0.03;_bq3.copy(_bt).addScaledVector(_bq1,eps).normalize();const R1=boulderRad(b,_bq3);_bq3.copy(_bt).addScaledVector(_bq2,eps).normalize();const R2=boulderRad(b,_bq3);
  outN.copy(_bt).addScaledVector(_bq1,-(R1-R0)/(eps*R0)).addScaledVector(_bq2,-(R2-R0)/(eps*R0)).normalize();return(d-R0)*outN.dot(_bt)}
// height of the rock's top surface above (x,z), or -1e9 if (x,z) is outside its outline
function boulderTop(b,x,z){const dx=x-b.c.x,dz=z-b.c.z,dh2=dx*dx+dz*dz;let R=b.r;for(let k=0;k<4;k++){if(dh2>=R*R)return -1e9;const y=Math.sqrt(R*R-dh2);_bq3.set(dx,y,dz).normalize();R=boulderRad(b,_bq3)}
  return dh2>=R*R?-1e9:b.c.y+Math.sqrt(R*R-dh2)}

/* ================= world meshes ================= */
const Yax=new V(0,1,0),_m=new THREE.Matrix4(),_q=new Q(),_s=new V(),_p=new V(),_d=new V();
let cardsMesh,grassMesh,leafBlobMesh,VINE_MESH=null;const VINES=[];
/* ----- vines are ropes hanging from their top: a held vine points from its top to the monkey; a free one swings back like a rigid rope pendulum ----- */
const _vq=new Q(),_vm=new THREE.Matrix4(),_vs=new V(),_vdn=new V(0,-1,0),_vtmp=new V();
function setVineDir(s,dir){s.dir.copy(dir);s.a.copy(s.top).addScaledVector(dir,s.len);s.ab.subVectors(s.b,s.a);s.c.copy(s.a).add(s.b).multiplyScalar(0.5);s.moved=true}
function updateVines(dt){let dirty=false;
  for(const s of VINES){
    if(!s.held){const sw=1-s.dir.dot(_vdn);if(sw<1e-7&&s.dw.lengthSq()<1e-8){if(s.moved){setVineDir(s,_vdn);s.moved=false;dirty=true}continue}
      // free rope: rigid-rod pendulum about the top (theta'' = -3g/2L sin theta), air damping
      _vtmp.copy(_vdn).addScaledVector(s.dir,-_vdn.dot(s.dir)).multiplyScalar(1.5*G/s.len);s.dw.addScaledVector(_vtmp,dt).multiplyScalar(Math.exp(-0.35*dt));
      _vtmp.copy(s.dir).addScaledVector(s.dw,dt).normalize();s.dw.addScaledVector(_vtmp,-s.dw.dot(_vtmp));setVineDir(s,_vtmp)}
    if(s.moved&&VINE_MESH){_vtmp.copy(s.dir).negate();_vq.setFromUnitVectors(Yax,_vtmp);_vs.set(s.r,s.len,s.r);VINE_MESH.setMatrixAt(s.vi,_vm.compose(s.c,_vq,_vs));dirty=true}
    s.held=false}
  if(dirty)VINE_MESH.instanceMatrix.needsUpdate=true}
const depthAlpha=map=>new THREE.MeshDepthMaterial({depthPacking:THREE.RGBADepthPacking,map,alphaTest:0.5});
{
  const col=new THREE.Color();
  const bark=segs.filter(s=>s.kind==='trunk'||s.kind==='branch'||s.kind==='post'),vines=segs.filter(s=>s.kind==='vine'),palms=segs.filter(s=>s.kind==='palm'),stems=segs.filter(s=>s.kind==='stem');
  const inst=(list,geo,mat,colorFn,shadow=true)=>{const m=new THREE.InstancedMesh(geo,mat,Math.max(1,list.length));
    list.forEach((s,i)=>{_d.copy(s.ab).divideScalar(s.len);_q.setFromUnitVectors(Yax,_d);_s.set(s.r,s.len,s.r);m.setMatrixAt(i,_m.compose(s.c,_q,_s));if(colorFn){colorFn(col,s);m.setColorAt(i,col)}});
    m.castShadow=shadow;m.receiveShadow=true;scene.add(m);return m};
  inst(bark,new THREE.CylinderGeometry(0.72,1,1,10,1),new THREE.MeshStandardMaterial({map:barkTex,roughness:0.95}),(c,s)=>c.setHSL(0.07+R()*0.03,0.25+R()*0.15,0.5+R()*0.25).convertSRGBToLinear());
  VINE_MESH=inst(vines,new THREE.CylinderGeometry(1,1,1,6,1),new THREE.MeshStandardMaterial({color:C(0x4d7a2a),roughness:0.9}));vines.forEach((s,i)=>{s.vi=i;s.top=s.b;s.dir=new V(0,-1,0);s.dw=new V();VINES.push(s)});
  inst(palms,new THREE.CylinderGeometry(0.85,1,1,10,1),new THREE.MeshStandardMaterial({map:palmTex,roughness:0.95}));
  inst(stems,new THREE.CylinderGeometry(0.7,1,1,9,1),new THREE.MeshStandardMaterial({color:C(0x6f8a3a),roughness:0.8}),(c)=>c.setHSL(0.2+R()*0.05,0.4,0.45+R()*0.1).convertSRGBToLinear());
  // lumpy canopy blobs
  const ig=new THREE.IcosahedronGeometry(1,1);{const p=ig.attributes.position;for(let i=0;i<p.count;i++){_p.fromBufferAttribute(p,i);const k=1+Math.sin(_p.x*5.1)*0.09+Math.cos(_p.y*4.3+_p.z*3.7)*0.1;p.setXYZ(i,_p.x*k,_p.y*k,_p.z*k)}ig.computeVertexNormals()}
  leafBlobMesh=new THREE.InstancedMesh(ig,new THREE.MeshStandardMaterial({flatShading:true,roughness:0.85}),blobs.length);
  blobs.forEach(([p,r],i)=>{_q.setFromEuler(new THREE.Euler(R()*3,R()*3,R()*3));_s.set(r,r*0.72,r);leafBlobMesh.setMatrixAt(i,_m.compose(p,_q,_s));col.setHSL(0.24+R()*0.09,0.5+R()*0.2,0.2+R()*0.13);leafBlobMesh.setColorAt(i,col.convertSRGBToLinear())});
  leafBlobMesh.castShadow=true;leafBlobMesh.receiveShadow=true;scene.add(leafBlobMesh);
  const per=S.quality==='high'?5:2,N=blobs.length*per;
  cardsMesh=new THREE.InstancedMesh(new THREE.PlaneGeometry(1,1),new THREE.MeshStandardMaterial({map:leafTex,alphaTest:0.5,side:THREE.DoubleSide,roughness:0.8}),N);
  let k=0;blobs.forEach(([p,r])=>{for(let j=0;j<per;j++){_d.set(R()-0.5,(R()-0.35)*0.8,R()-0.5).normalize();_p.copy(p).addScaledVector(_d,r*(0.85+R()*0.25));_q.setFromEuler(new THREE.Euler(R()*3,R()*3,R()*3));const sz=r*(0.9+R()*0.6);_s.set(sz,sz,sz);cardsMesh.setMatrixAt(k++,_m.compose(_p,_q,_s))}});
  cardsMesh.receiveShadow=true;scene.add(cardsMesh);
  // palm fronds
  const fg=new THREE.PlaneGeometry(0.62,3.0,1,10).translate(0,1.5,0);{const p=fg.attributes.position;for(let i=0;i<p.count;i++){const y=p.getY(i),x=p.getX(i);p.setZ(i,-0.09*y*y-Math.abs(x)*0.25)}fg.computeVertexNormals()}
  const fronds=[];PALMS.forEach(P=>{const n=11+(R()*4|0);for(let i=0;i<n;i++)fronds.push([P.top,i/n*TAU+R()*0.4,0.75+R()*0.7,0.8+R()*0.35])});
  const fm=new THREE.InstancedMesh(fg,new THREE.MeshStandardMaterial({map:frondTex,alphaTest:0.5,side:THREE.DoubleSide,roughness:0.8}),fronds.length);
  fronds.forEach(([t,a,tilt,sc],i)=>{const e=new THREE.Euler(tilt,a,0,'YXZ');_q.setFromEuler(e);_s.setScalar(sc);fm.setMatrixAt(i,_m.compose(t,_q,_s))});
  fm.castShadow=true;fm.customDepthMaterial=depthAlpha(frondTex);fm.receiveShadow=true;scene.add(fm);
  // banana leaves (huge paddles) + bunch stalk + heart
  const lg=new THREE.PlaneGeometry(0.62,2.2,2,10).translate(0,1.1,0);{const p=lg.attributes.position;for(let i=0;i<p.count;i++){const y=p.getY(i),x=p.getX(i);p.setZ(i,-0.16*y*y+x*x*0.6)}lg.computeVertexNormals()}
  const leaves=[];BPLANTS.forEach(B=>B.leaves.forEach(L=>leaves.push([B.top,L])));
  const lm=new THREE.InstancedMesh(lg,new THREE.MeshStandardMaterial({map:bleafTex,alphaTest:0.4,side:THREE.DoubleSide,roughness:0.7}),leaves.length);
  leaves.forEach(([t,L],i)=>{_q.setFromEuler(new THREE.Euler(L.tilt,L.a,0,'YXZ'));_s.set(1,L.len/2.2,1);lm.setMatrixAt(i,_m.compose(t,_q,_s));lm.setColorAt(i,col.setHSL(0.25+R()*0.04,0.45,0.42+R()*0.12).convertSRGBToLinear())});
  lm.castShadow=true;lm.customDepthMaterial=depthAlpha(bleafTex);lm.receiveShadow=true;scene.add(lm);
  const stalkG=new THREE.CylinderGeometry(0.025,0.03,1,6),heartG=new THREE.SphereGeometry(0.09,10,8).scale(1,1.8,1);
  const sm=new THREE.InstancedMesh(stalkG,new THREE.MeshStandardMaterial({color:C(0x6b7a35),roughness:0.8}),BPLANTS.length*2),hm=new THREE.InstancedMesh(heartG,new THREE.MeshStandardMaterial({color:C(0x6a2440),roughness:0.6}),BPLANTS.length);
  BPLANTS.forEach((B,i)=>{const pts=[[B.top,B.bunchTop],[B.bunchTop,B.bunchBot]];pts.forEach(([a,b],k)=>{_d.subVectors(b,a);const L=_d.length();_q.setFromUnitVectors(Yax,_d.normalize());_s.set(1,L,1);_p.addVectors(a,b).multiplyScalar(0.5);sm.setMatrixAt(i*2+k,_m.compose(_p,_q,_s))});
    _q.identity();_s.setScalar(1);hm.setMatrixAt(i,_m.compose(B.bunchBot.clone().add(new V(0,-0.12,0)),_q,_s))});
  sm.castShadow=hm.castShadow=true;scene.add(sm);scene.add(hm);
  // boulders
  const bg=new THREE.IcosahedronGeometry(1,3);{const p=bg.attributes.position;for(let i=0;i<p.count;i++){_p.fromBufferAttribute(p,i);const k=1+fbm(_p.x*1.6+3,_p.y*1.6+_p.z*1.3,3)*0.13;p.setXYZ(i,_p.x*k,_p.y*k,_p.z*k)}bg.computeVertexNormals()}
  const bm=new THREE.InstancedMesh(bg,new THREE.MeshStandardMaterial({map:rockTex,roughness:0.92,flatShading:true}),BOULDERS.length);
  BOULDERS.forEach((b,i)=>{_q.setFromEuler(new THREE.Euler(R()*3,R()*3,R()*3));b.q=_q.clone();b.qi=_q.clone().invert();_s.setScalar(b.r);bm.setMatrixAt(i,_m.compose(b.c,_q,_s));bm.setColorAt(i,col.setHSL(0.08,0.06+R()*0.06,0.62+R()*0.2).convertSRGBToLinear())});
  bm.castShadow=true;bm.receiveShadow=true;scene.add(bm);
  // ground cover: grass, ferns, bushes, flowers, pebbles — dense near the grove, sparser across the island
  const scatter=(n,fn)=>{let i=0,t=0;while(i<n&&t<n*8){t++;const near=R()<0.55,a=R()*TAU,d=near?Math.sqrt(R())*90:Math.sqrt(R())*260,x=(near?10:IC.x)+Math.cos(a)*d*1.2,z=(near?-6:IC.z)+Math.sin(a)*d;
    const h=H(x,z);if(h<1.2||h>50)continue;const w=waterInfo(x,z);if(w.y>h-0.15)continue;Hn(x,z,_d);if(_d.y<0.8)continue;if(fn(i,x,z,h))i++}};
  const NG=S.quality==='high'?6000:2600;grassMesh=new THREE.InstancedMesh(new THREE.PlaneGeometry(1,1).translate(0,0.5,0),new THREE.MeshStandardMaterial({map:grassTex,alphaTest:0.45,side:THREE.DoubleSide,roughness:1}),NG);
  scatter(NG,(i,x,z,h)=>{const s=0.2+R()*0.28;_q.setFromEuler(new THREE.Euler(0,R()*TAU,0));_s.set(s*1.5,s,s);_p.set(x,h-0.04,z);grassMesh.setMatrixAt(i,_m.compose(_p,_q,_s));return true});
  grassMesh.receiveShadow=true;scene.add(grassMesh);
  const NF=900,fern=new THREE.InstancedMesh(new THREE.PlaneGeometry(1,1).translate(0,0.5,0).rotateX(-0.5),new THREE.MeshStandardMaterial({map:leafTex,alphaTest:0.5,side:THREE.DoubleSide,roughness:0.9}),NF*3);
  let fi=0;scatter(NF,(i,x,z,h)=>{const s=0.5+R()*0.6;for(let k=0;k<3;k++){_q.setFromEuler(new THREE.Euler(0,R()*TAU,0));_s.setScalar(s);_p.set(x,h-0.05,z);fern.setMatrixAt(fi++,_m.compose(_p,_q,_s))}return true});
  fern.receiveShadow=true;scene.add(fern);
  const NB=700,bu=new THREE.InstancedMesh(ig,new THREE.MeshStandardMaterial({flatShading:true,roughness:0.9}),NB);
  scatter(NB,(i,x,z,h)=>{if(Math.hypot(x-POND.x,z-POND.z)<POND.r+1)return false;const s=0.4+R()*0.9;_q.setFromEuler(new THREE.Euler(R(),R()*6,R()));_s.set(s*1.3,s*0.8,s*1.3);_p.set(x,h+s*0.3,z);bu.setMatrixAt(i,_m.compose(_p,_q,_s));bu.setColorAt(i,col.setHSL(0.22+R()*0.1,0.45+R()*0.2,0.18+R()*0.1).convertSRGBToLinear());return true});
  bu.castShadow=true;bu.receiveShadow=true;scene.add(bu);
  const NFl=700,fl=new THREE.InstancedMesh(new THREE.SphereGeometry(0.04,6,4),new THREE.MeshStandardMaterial({roughness:0.6,emissive:0x111111}),NFl);const fc=[0xff6b9a,0xffd23f,0xffffff,0xb48cff,0xff8a3d];
  scatter(NFl,(i,x,z,h)=>{_q.identity();_s.setScalar(0.7+R()*0.6);_p.set(x,h+0.22+R()*0.2,z);fl.setMatrixAt(i,_m.compose(_p,_q,_s));fl.setColorAt(i,C(fc[(R()*fc.length)|0]));return true});scene.add(fl);
}
// dust motes / pollen
const motes=(()=>{const n=260,g=new THREE.BufferGeometry(),a=new Float32Array(n*3);for(let i=0;i<n*3;i++)a[i]=(R()-0.5)*30;g.setAttribute('position',new THREE.BufferAttribute(a,3));
  const t=ctex(32,32,(c,w,h)=>{const gr=c.createRadialGradient(16,16,0,16,16,16);gr.addColorStop(0,'rgba(255,250,220,1)');gr.addColorStop(1,'rgba(255,250,220,0)');c.fillStyle=gr;c.fillRect(0,0,w,h)});
  const p=new THREE.Points(g,new THREE.PointsMaterial({map:t,size:0.07,transparent:true,depthWrite:false,opacity:0.7}));p.frustumCulled=false;scene.add(p);return p})();

/* ================= mission props: golden bananas, rings, flags, beacon ================= */
const goldGeo=(()=>{const parts=[];for(let k=0;k<3;k++){const t=new THREE.TorusGeometry(0.15,0.042,7,14,Math.PI*0.7);t.rotateZ(-0.2+k*0.2);t.rotateY((k-1)*0.45);t.translate(0,-0.05,0);parts.push(t)}
  const m=new THREE.BufferGeometry();let pos=[],nor=[],idx=[],off=0;parts.forEach(t=>{const P_=t.attributes.position,N=t.attributes.normal;for(let i=0;i<P_.count;i++){pos.push(P_.getX(i),P_.getY(i),P_.getZ(i));nor.push(N.getX(i),N.getY(i),N.getZ(i))}t.index.array.forEach(v=>idx.push(v+off));off+=P_.count});
  m.setAttribute('position',new THREE.Float32BufferAttribute(pos,3));m.setAttribute('normal',new THREE.Float32BufferAttribute(nor,3));m.setIndex(idx);return m})();
const goldMat=new THREE.MeshStandardMaterial({color:C(0xffd23a),emissive:C(0x6a4a00),roughness:0.3,metalness:0.6});
const beamMat=new THREE.MeshBasicMaterial({color:C(0xffe08a),transparent:true,opacity:0.16,depthWrite:false,blending:THREE.AdditiveBlending});
const beamGeo=new THREE.CylinderGeometry(0.12,0.3,1,10,1,true).translate(0,0.5,0);
const GOLD=(()=>{const gy=(x,z,o)=>new V(x,H(x,z)+o,z);const b1=TR.B1,b2=TR.B2,c0=CR.bars[0],c1=CR.bars[1];
  const pts=[gy(3,1,0.6),gy(-4,-1,0.6),gy(6.5,3.5,0.6),gy(-9,2,0.6),b1.a.clone().lerp(b1.b,0.55).add(new V(0,-0.55,0)),b1.b.clone().add(new V(0,-0.55,0)),
    TR.T1.at(9).add(new V(0,0,0.85)),b2.a.clone().lerp(b2.b,0.4).add(new V(0,-0.55,0)),TR.V1.a.clone().lerp(TR.V1.b,0.45).add(new V(0.4,0,0)),BIG.at(6).add(new V(0,0,1.45)),
    c0.a.clone().lerp(c0.b,0.8).add(new V(0,-0.55,0)),c1.a.clone().lerp(c1.b,0.25).add(new V(0,-0.55,0))];
  return pts.map(p=>{const g=new THREE.Group();const m=new THREE.Mesh(goldGeo,goldMat);m.castShadow=true;g.add(m);const b=new THREE.Mesh(beamGeo,beamMat);b.scale.set(1,6,1);g.add(b);g.position.copy(p);g.visible=false;scene.add(g);return{p:p.clone(),g,got:false}})})();
const ringMat=new THREE.MeshStandardMaterial({color:C(0xffc83d),emissive:C(0x8a5a00),roughness:0.4,metalness:0.3});
const rings=CR.rings.map(p=>{const m=new THREE.Mesh(new THREE.TorusGeometry(1.25,0.07,10,40),ringMat.clone());m.position.copy(p);m.rotation.y=Math.PI/2;m.visible=false;scene.add(m);return m});
const flag=(()=>{const g=new THREE.Group();const pole=new THREE.Mesh(new THREE.CylinderGeometry(0.04,0.04,2.4,8),new THREE.MeshStandardMaterial({color:C(0xdddddd)}));pole.position.y=1.2;g.add(pole);
  const cg=new THREE.PlaneGeometry(1.2,0.75,12,4);cg.translate(0.6,0,0);const cloth=new THREE.Mesh(cg,new THREE.MeshStandardMaterial({color:C(0xff5a3c),side:THREE.DoubleSide,roughness:0.8}));cloth.position.y=2;g.add(cloth);
  g.position.copy(BIG.top).add(new V(0,-0.2,0));g.traverse(o=>{if(o.isMesh)o.castShadow=true});scene.add(g);g.userData.cloth=cloth;g.userData.base=cg.attributes.position.array.slice();return g})();
const finishFlag=(()=>{const g=flag.clone();g.userData=flag.userData;g.position.copy(CR.finish.b).add(new V(0,0.1,0));g.scale.setScalar(0.6);scene.add(g);g.visible=false;return g})();
const beacon=(()=>{const g=new THREE.Group();const b=new THREE.Mesh(new THREE.CylinderGeometry(0.35,0.35,1,16,1,true).translate(0,0.5,0),new THREE.MeshBasicMaterial({color:C(0xffd25a),transparent:true,opacity:0.22,depthWrite:false,blending:THREE.AdditiveBlending,side:THREE.DoubleSide}));b.scale.y=30;g.add(b);
  const r=new THREE.Mesh(new THREE.TorusGeometry(0.55,0.04,8,32),new THREE.MeshBasicMaterial({color:C(0xffd25a)}));r.rotation.x=Math.PI/2;g.add(r);g.userData.ring=r;g.visible=false;scene.add(g);return g})();
