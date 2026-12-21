/* ================= visible monkey body ================= */
const furMat=new THREE.MeshStandardMaterial({color:C(0x4e321e),roughness:1});
const skinMat=new THREE.MeshStandardMaterial({color:C(0x2e2019),roughness:0.75});
const bellyMat=new THREE.MeshStandardMaterial({color:C(0x8a6a4a),roughness:1});
const cylT=new THREE.CylinderGeometry(0.78,1,1,9,1),cylG=new THREE.CylinderGeometry(1,1,1,7,1),sphG=new THREE.SphereGeometry(1,12,9);
const body=new THREE.Group();scene.add(body);
function mk(g,m,parent=body){const o=new THREE.Mesh(g,m);o.castShadow=true;o.frustumCulled=false;parent.add(o);return o}
const torso=mk(cylG,furMat),chest=mk(sphG,furMat),hipM=mk(sphG,furMat),belly=mk(sphG,bellyMat);
function buildHand(foot,side){const g=new THREE.Group();body.add(g);
  const palm=mk(sphG,skinMat,g);palm.scale.set(foot?0.05:0.045,foot?0.085:0.06,0.024);palm.position.y=foot?0.06:0.05;
  const fingers=[];for(let k=0;k<4;k++){const f=new THREE.Group();f.position.set((k-1.5)*0.021,foot?0.13:0.1,0);g.add(f);
    const a=mk(cylG,skinMat,f);a.scale.set(0.009,0.036,0.009);a.position.y=0.018;const j=new THREE.Group();j.position.y=0.036;f.add(j);const b=mk(cylG,skinMat,j);b.scale.set(0.0085,0.03,0.0085);b.position.y=0.015;fingers.push([f,j])}
  const th=new THREE.Group();th.position.set(-side*0.04,0.04,0.012);th.rotation.z=side*0.9;g.add(th);const ta=mk(cylG,skinMat,th);ta.scale.set(0.011,0.045,0.011);ta.position.y=0.022;
  return{g,fingers,th}}
LIMBS.forEach(l=>{l.up=mk(cylT,furMat);l.lo=mk(cylT,furMat);l.hand=buildHand(!l.arm,l.side);l.vis=new V();l.init=false;l.curl=0.2;
  l.dot=new THREE.Mesh(new THREE.TorusGeometry(1,0.22,6,20),new THREE.MeshBasicMaterial({color:l.arm?0x6dff4a:0x4ac8ff,depthTest:false,transparent:true,opacity:0.95,toneMapped:false}));l.dot.renderOrder=10;scene.add(l.dot)});
const itemDot=new THREE.Mesh(new THREE.TorusGeometry(1,0.22,6,20),new THREE.MeshBasicMaterial({color:0xffd23a,depthTest:false,transparent:true,opacity:0.95,toneMapped:false}));itemDot.renderOrder=10;scene.add(itemDot);
const tail=[];for(let i=0;i<9;i++)tail.push(mk(cylG,furMat));
const _bx2=new V(),_by2=new V(),_bz2=new V(),_bm2=new THREE.Matrix4();
function orient(o,yDir,zHint){_by2.copy(yDir).normalize();_bz2.copy(zHint).addScaledVector(_by2,-zHint.dot(_by2));if(_bz2.lengthSq()<1e-6)_bz2.set(1,0,0).cross(_by2);_bz2.normalize();_bx2.crossVectors(_by2,_bz2);_bm2.makeBasis(_bx2,_by2,_bz2);o.quaternion.setFromRotationMatrix(_bm2)}
const _pc=new V(),_pq=new Q();
function placeCyl(m,a,b,r){_pc.subVectors(b,a);const len=_pc.length()||1e-4;m.position.addVectors(a,b).multiplyScalar(0.5);_pq.setFromUnitVectors(Yax,_pc.divideScalar(len));m.quaternion.copy(_pq);m.scale.set(r,len,r)}
const _r2=new V(),_tgt=new V(),_el=new V(),_hint=new V(),_mid=new V(),_pn=new V(),_wr=new V(),_bX=new V(),_bY=new V(),_bZ=new V(),_dd2=new V(),_dir2=new V(),_tb=new V(),_tc=new V();
function updateBody(dt,t){
  _bX.set(1,0,0).applyQuaternion(P.q);_bY.set(0,1,0).applyQuaternion(P.q);_bZ.set(0,0,1).applyQuaternion(P.q);
  const n=nGrips(),hs=Math.hypot(P.v.x,P.v.z),walk=P.mode==='ground'?clamp(hs/2.5,0,1):0;
  toWorld(_tb.set(0,0.2,0),_tmp);toWorld(_tc.set(0,-0.22,0),_root);
  placeCyl(torso,_tmp,_root,0.15);chest.position.copy(_tmp);chest.scale.setScalar(0.165);hipM.position.copy(_root);hipM.scale.setScalar(0.15);
  belly.position.copy(_tmp).lerp(_root,0.5).addScaledVector(_bZ,-0.07);belly.scale.setScalar(0.13);
  const gy=groundProbe(P.x).y;
  for(let i=0;i<4;i++){const l=LIMBS[i];limbRoot(i,_r2);const g=P.grips[i];let curl,palm;
    if(l.arm)_r2.addScaledVector(_bY,-0.08).addScaledVector(_bZ,0.05).addScaledVector(_bX,l.side*0.05);
    const VL=l.arm?l.L+0.12:l.L;
    if(g){anchorOf(g,_r2,_tgt);gripNormal(g,_r2,_pn).negate();palm=_pn;curl=0.95;if(g.seg&&g.seg.r<0.09&&l.arm)_tgt.addScaledVector(camR,l.side*0.055).addScaledVector(camU,i?0.07:-0.03)}
    else if(l.arm&&P.held[i]){_tgt.copy(handPos(i));palm=_pn.copy(camF);curl=0.7}
    else if(P.transit[i]>0&&P.pending[i]){anchorOf(P.pending[i],_r2,_tgt);_tgt.addScaledVector(_pn.copy(P.pending[i].n||up),0.12);palm=_pn.copy(camF);curl=0.3}
    else if(P.mode==='ground'){const ph=P.phase+(i===0?0:i===1?Math.PI:i===2?Math.PI*0.5:Math.PI*1.5);
      _tgt.copy(_r2).addScaledVector(_bY,(l.arm?0.18:-0.02)+Math.sin(ph)*0.22*walk).addScaledVector(_bX,l.side*0.05);
      _tgt.y=gy+0.04+Math.max(0,Math.cos(ph))*0.1*walk;palm=_pn.copy(_bY).negate();curl=l.arm?1:0.25}
    else if(P.mode==='swim'){const ph=P.phase+i*Math.PI*0.5;_tgt.copy(_r2).addScaledVector(_bY,(l.arm?0.3:-0.35)+Math.sin(ph)*0.15).addScaledVector(_bZ,-0.25+Math.cos(ph)*0.1).addScaledVector(_bX,l.side*0.12);palm=_pn.copy(_bY).negate();curl=0.2}
    else if(l.arm){const reach=IN.hold[i]?0.62:0.42;_tgt.copy(_r2).addScaledVector(camF,reach).addScaledVector(camU,0.04).addScaledVector(camR,l.side*0.1);palm=_pn.copy(camF);curl=IN.hold[i]?0.35:0.15}
    else{_tgt.copy(_r2).addScaledVector(_bY,-0.5).addScaledVector(_bZ,-0.15);palm=_pn.copy(_bZ).negate();curl=0.4}
    if(!l.init){l.vis.copy(_tgt);l.init=true}
    l.vis.lerp(_tgt,Math.min(1,dt*(g?32:14)));l.curl+=(curl-l.curl)*Math.min(1,dt*14);
    _dd2.subVectors(l.vis,_r2);let d=_dd2.length();const Lv=VL*0.98;if(d>Lv){_dd2.multiplyScalar(Lv/d);d=Lv;l.vis.copy(_r2).add(_dd2)}
    _dir2.copy(_dd2).divideScalar(d||1);
    if(l.arm)_hint.copy(_bY).negate().addScaledVector(_bX,l.side*0.7).addScaledVector(_bZ,0.3);else _hint.copy(_bZ).negate().addScaledVector(_bY,-0.2).addScaledVector(_bX,l.side*0.3);
    _hint.addScaledVector(_dir2,-_hint.dot(_dir2)).normalize();
    const hh=Math.sqrt(Math.max(0,VL*VL/4-d*d/4));_mid.copy(_r2).addScaledVector(_dd2,0.5);_el.copy(_mid).addScaledVector(_hint,hh);
    _wr.copy(l.vis).addScaledVector(_dir2,-0.02);
    placeCyl(l.up,_r2,_el,l.arm?0.046:0.065);placeCyl(l.lo,_el,_wr,l.arm?0.038:0.05);
    const H_=l.hand;H_.g.position.copy(_wr);_tmp.subVectors(_wr,_el);orient(H_.g,_tmp,palm);
    for(const[f,j]of H_.fingers){f.rotation.x=l.curl*1.35;j.rotation.x=l.curl*1.6}H_.th.rotation.x=l.curl*0.9;
    const c=P.cand[i];
    if(S.help!==false&&c&&!g&&screen==='game'){limbRoot(i,_r2);anchorOf(c,_r2,l.dot.position);l.dot.visible=true;l.dot.quaternion.copy(camera.quaternion);l.dot.scale.setScalar(l.dot.position.distanceTo(camera.position)*(l.arm?0.016:0.011)*(1+Math.sin(t*10)*0.15))}else l.dot.visible=false}
  const ic=itemCand[1]||itemCand[0];
  if(S.help!==false&&ic&&screen==='game'){itemDot.position.copy(ic.item?ic.item.p:ic.finger.p);itemDot.visible=true;itemDot.quaternion.copy(camera.quaternion);itemDot.scale.setScalar(itemDot.position.distanceTo(camera.position)*0.02*(1+Math.sin(t*8)*0.2))}else itemDot.visible=false;
  // tail: a damped chain that lags behind the body's motion
  toWorld(_tb.set(0,-0.3,0.08),_root);_dir2.copy(_bY).multiplyScalar(-0.5).addScaledVector(_bZ,0.6).normalize();
  for(let k=0;k<tail.length;k++){_dir2.addScaledVector(up,0.12-(P.mode==='swing'||P.mode==='suspend'?0.25:0)).addScaledVector(_bX,Math.sin(t*1.7+k*0.7)*0.1).addScaledVector(P.v,-0.012).normalize();
    _tmp.copy(_root).addScaledVector(_dir2,0.1);placeCyl(tail[k],_root,_tmp,0.032-k*0.0024);_root.copy(_tmp)}
}
