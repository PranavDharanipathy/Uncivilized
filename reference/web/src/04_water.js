/* ================= water rendering ================= */
const WU={time:{value:0},sunDir:{value:new V(0,1,0)},sunCol:{value:new V(1,1,1)},skyCol:{value:new V(0.4,0.6,0.9)},horCol:{value:new V(0.7,0.8,0.85)},
  fogColor:{value:new V()},fogDensity:{value:0.005},light:{value:1}};
const waterMat=(kAbs,tint,flowSpeed)=>new THREE.ShaderMaterial({transparent:true,depthWrite:false,side:THREE.DoubleSide,
  uniforms:Object.assign({},WU,{kAbs:{value:kAbs},tint:{value:new V(...tint)},ocean:{value:flowSpeed<0?1:0}}),
  vertexShader:`attribute float depth;attribute vec3 flow;uniform float time,ocean;varying vec3 vW;varying float vD;varying vec3 vF;
  void main(){vec3 p=position;if(ocean>0.5){p.y+=0.16*sin(p.x*0.09+time*1.1)+0.11*sin(p.z*0.13-time*0.9+1.3)+0.06*sin((p.x+p.z)*0.31+time*1.9);}
   vec4 w=modelMatrix*vec4(p,1.);vW=w.xyz;vD=depth+(p.y-position.y);vF=flow;gl_Position=projectionMatrix*viewMatrix*w;}`,
  fragmentShader:`uniform float time,kAbs,fogDensity,light,ocean;uniform vec3 sunDir,sunCol,skyCol,horCol,fogColor,tint;varying vec3 vW;varying float vD;varying vec3 vF;
  float h21(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
  float vn(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h21(i),h21(i+vec2(1,0)),f.x),mix(h21(i+vec2(0,1)),h21(i+vec2(1,1)),f.x),f.y);}
  float hgt(vec2 p){vec2 fl=vF.xy*time;float s=0.;s+=vn(p*0.9-fl*0.9+vec2(time*0.15,0.))*0.5;s+=vn(p*2.3-fl*1.2+vec2(0.,time*0.23))*0.25;s+=vn(p*5.1-fl*1.6-time*0.31)*0.12;return s;}
  void main(){if(vD<-0.02)discard;
   vec2 p=vW.xz;float e=0.08;float h0=hgt(p),hx=hgt(p+vec2(e,0.)),hz=hgt(p+vec2(0.,e));float amp=0.35+min(vF.z,4.)*0.25;
   vec3 n=normalize(vec3(-(hx-h0)/e*amp,1.,-(hz-h0)/e*amp));
   if(ocean>0.5){n.x+=-0.16*0.09*cos(p.x*0.09+time*1.1)-0.06*0.31*cos((p.x+p.y)*0.31+time*1.9);n.z+=-0.11*0.13*cos(p.y*0.13-time*0.9+1.3)-0.06*0.31*cos((p.x+p.y)*0.31+time*1.9);n=normalize(n);}
   vec3 v=normalize(cameraPosition-vW);bool below=!gl_FrontFacing;if(below)n=-n;
   float cosV=max(dot(n,v),0.);float F=0.02+0.98*pow(1.-cosV,5.);
   vec3 r=reflect(-v,n);vec3 refl=mix(horCol,skyCol,smoothstep(0.,0.45,r.y));
   float sd=max(dot(r,sunDir),0.);refl+=sunCol*(pow(sd,700.)*14.+pow(sd,90.)*0.6)*step(0.,sunDir.y);
   vec3 body=tint*light;
   float a=1.-exp(-max(vD,0.)*kAbs);
   float foam=smoothstep(0.35,0.0,vD)*smoothstep(0.35,0.75,vn(p*3.+time*0.5))+smoothstep(2.2,4.,vF.z)*smoothstep(0.55,0.8,vn(p*vec2(1.5,4.)-vF.xy*time*2.));
   vec3 col;float alpha;
   if(below){float win=smoothstep(0.62,0.7,cosV);col=mix(tint*light*0.8,horCol*1.1+sunCol*0.25,win);alpha=0.92;}
   else{col=mix(body,refl,F);alpha=clamp(max(a*0.92,F)+foam*0.7,0.,0.97);col=mix(col,vec3(0.9)*light*1.1,clamp(foam,0.,1.));}
   float dist=length(cameraPosition-vW);float fg=1.-exp(-fogDensity*fogDensity*dist*dist);col=mix(col,fogColor,fg);
   gl_FragColor=vec4(col,alpha);
   #include <tonemapping_fragment>
   #include <encodings_fragment>
  }`});
const WATERS=[];
function waterGrid(cx,cz,w,d,res,y,mat,ocean,maxR){const nx=Math.ceil(w/res),nz=Math.ceil(d/res);const g=new THREE.PlaneGeometry(w,d,nx,nz).rotateX(-Math.PI/2);
  const p=g.attributes.position,dep=new Float32Array(p.count),fl=new Float32Array(p.count*3);
  for(let i=0;i<p.count;i++){const x=p.getX(i)+cx,z=p.getZ(i)+cz;p.setX(i,x);p.setZ(i,z);p.setY(i,y);dep[i]=y-H(x,z);if(maxR&&Math.hypot(x-cx,z-cz)>maxR)dep[i]=-1;if(!ocean){const wi=waterInfo(x,z);fl[i*3]=wi.cur.x;fl[i*3+1]=wi.cur.z;fl[i*3+2]=wi.cur.length()}}
  g.setAttribute('depth',new THREE.BufferAttribute(dep,1));g.setAttribute('flow',new THREE.BufferAttribute(fl,3));
  const m=new THREE.Mesh(g,mat);m.renderOrder=2;m.frustumCulled=false;scene.add(m);WATERS.push(m);return m}
// ocean (clear, blue-green), lake (tea-green, murkier), pond, river (silty)
waterGrid(IC.x,IC.z,2600,2600,14,0,waterMat(0.32,[0.02,0.13,0.16],-1),true);
waterGrid(LAKE.x,LAKE.z,(LAKE.r+26)*2,(LAKE.r+26)*2,1.5,LAKE.y,waterMat(0.75,[0.03,0.12,0.10],0.2),false,LAKE.r+3);
waterGrid(POND.x,POND.z,(POND.r+2)*2,(POND.r+2)*2,0.6,POND_Y,waterMat(0.9,[0.03,0.11,0.09],0.1),false,POND.r+0.6);
{ // river ribbon following the valley, sloped surface, flow attribute drives ripple advection and rapids foam
  const N=RIVER.nodes,pos=[],dep=[],fl=[],idx=[];let row=0;const K=7;
  for(let k=0;k<N.length-1;k++){const [ax,az]=N[k],[bx,bz]=N[k+1],L=Math.hypot(bx-ax,bz-az),steps=Math.ceil(L/2);const dx=(bx-ax)/L,dz=(bz-az)/L;
    for(let s=0;s<steps;s++){const t=s/steps,x=ax+(bx-ax)*t,z=az+(bz-az)*t,y=lerp(RIVER.y[k],RIVER.y[k+1],t),w=lerp(RIVER.w[k],RIVER.w[k+1],t)+1.2,sl=(RIVER.y[k]-RIVER.y[k+1])/L,sp=clamp(0.7+sl*28,0.5,4.5);
      for(let c=0;c<K;c++){const o=(c/(K-1)-0.5)*2*w,px=x-dz*o,pz=z+dx*o;pos.push(px,y,pz);dep.push(y-H(px,pz));const f=sp*(1-0.65*(o/w)**2);fl.push(dx*f,dz*f,f)}
      if(row>0)for(let c=0;c<K-1;c++){const a=(row-1)*K+c,b=a+1,d=row*K+c,e=d+1;idx.push(a,b,d,b,e,d)}row++}}
  const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.Float32BufferAttribute(pos,3));g.setAttribute('depth',new THREE.Float32BufferAttribute(dep,1));g.setAttribute('flow',new THREE.Float32BufferAttribute(fl,3));g.setIndex(idx);
  const m=new THREE.Mesh(g,waterMat(1.3,[0.05,0.11,0.08],1));m.renderOrder=2;m.frustumCulled=false;scene.add(m);WATERS.push(m)}
function updateWaterUniforms(){WU.time.value=gameTime;WU.sunDir.value.copy(TOD.sunDir);const sc=TOD.sunCol,si=Math.min(TOD.sunI,2.7)/2.7;WU.sunCol.value.set(sc.r*si,sc.g*si,sc.b*si);
  WU.skyCol.value.set(hemi.color.r*1.2,hemi.color.g*1.2,hemi.color.b*1.3);WU.horCol.value.set(scene.fog.color.r,scene.fog.color.g,scene.fog.color.b);
  WU.fogColor.value.set(scene.fog.color.r,scene.fog.color.g,scene.fog.color.b);WU.fogDensity.value=scene.fog.density;WU.light.value=0.35+hemi.intensity*0.9+TOD.sunI*Math.max(0,TOD.sunDir.y)*0.45}

/* ================= particles: splashes, sprays, crumbs ================= */
const PART=(()=>{const n=500,g=new THREE.BufferGeometry(),pos=new Float32Array(n*3),col=new Float32Array(n*3);g.setAttribute('position',new THREE.BufferAttribute(pos,3));g.setAttribute('color',new THREE.BufferAttribute(col,3));
  const tex=ctex(32,32,(c,w,h)=>{const gr=c.createRadialGradient(16,16,0,16,16,16);gr.addColorStop(0,'rgba(255,255,255,1)');gr.addColorStop(1,'rgba(255,255,255,0)');c.fillStyle=gr;c.fillRect(0,0,w,h)});
  const m=new THREE.Points(g,new THREE.PointsMaterial({map:tex,size:0.09,vertexColors:true,transparent:true,depthWrite:false}));m.frustumCulled=false;scene.add(m);
  const P_=[];for(let i=0;i<n;i++){P_.push({p:new V(0,-999,0),v:new V(),life:0,g:1});pos[i*3+1]=-999}
  let k=0;return{emit(at,count,speed,color,up=1,grav=1){const c=new THREE.Color(color);for(let i=0;i<count;i++){const q=P_[k];k=(k+1)%n;q.p.copy(at);q.v.set((Math.random()-0.5)*speed,Math.random()*speed*up,(Math.random()-0.5)*speed);q.life=0.6+Math.random()*0.7;q.g=grav;col[k*3]=c.r;col[k*3+1]=c.g;col[k*3+2]=c.b}g.attributes.color.needsUpdate=true},
    update(dt){for(let i=0;i<n;i++){const q=P_[i];if(q.life<=0)continue;q.life-=dt;q.v.y-=9.8*q.g*dt;q.p.addScaledVector(q.v,dt);if(q.life<=0)q.p.y=-999;pos[i*3]=q.p.x;pos[i*3+1]=q.p.y;pos[i*3+2]=q.p.z}g.attributes.position.needsUpdate=true}}})();
function splash(at,strength){PART.emit(at,Math.min(60,8+strength*6),1.2+strength*0.4,0xd8eef0,1.6);AU.splash(strength)}

/* ================= rain ================= */
const RAIN=(()=>{const n=1400,g=new THREE.BufferGeometry(),pos=new Float32Array(n*6);g.setAttribute('position',new THREE.BufferAttribute(pos,3));
  const off=[];for(let i=0;i<n;i++)off.push([(Math.random()-0.5)*40,Math.random()*24,(Math.random()-0.5)*40]);
  const m=new THREE.LineSegments(g,new THREE.LineBasicMaterial({color:0xaabbcc,transparent:true,opacity:0,depthWrite:false}));m.frustumCulled=false;scene.add(m);
  return{update(dt,cam,amt){m.visible=amt>0.02;m.material.opacity=amt*0.45;if(!m.visible)return;for(let i=0;i<n;i++){const o=off[i];o[1]-=dt*11;if(o[1]<-4)o[1]+=24;
    const x=cam.x+o[0],y=cam.y+o[1],z=cam.z+o[2];pos[i*6]=x;pos[i*6+1]=y;pos[i*6+2]=z;pos[i*6+3]=x+0.03;pos[i*6+4]=y+0.45;pos[i*6+5]=z}g.attributes.position.needsUpdate=true}}})();
