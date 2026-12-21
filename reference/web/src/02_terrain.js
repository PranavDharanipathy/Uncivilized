/* ================= island terrain ================= */
const IC={x:10,z:-20};                       // island centre
const GRID={x0:IC.x-360,z0:IC.z-360,size:720,cell:1.5};GRID.n=Math.round(GRID.size/GRID.cell)+1;
const HG=new Float32Array(GRID.n*GRID.n);
// the old jungle grove (all hand-built courses live here) keeps its gentle terrain
const GROVE={x0:-38,x1:64,z0:-30,z1:28};
const POND={x:-10,z:9,r:6.5};
const Hold=(x,z)=>Math.sin(x*0.045)*1.5+Math.cos(z*0.05)*1.3+Math.sin((x+z)*0.11)*0.45+Math.sin(x*0.21-z*0.17)*0.2;
function groveH(x,z){const dx=x-POND.x,dz=z-POND.z,d=Math.sqrt(dx*dx+dz*dz);const u=Math.min(1,d/POND.r);return 8+Hold(x,z)-3.3*Math.pow(1-u*u,1.5)}   // smooth bowl: gentle shelving banks, ~2.3 m deep in the middle
const POND_Y=8+Hold(POND.x,POND.z)-0.95;
function rectDist(x,z,r){const dx=Math.max(r.x0-x,0,x-r.x1),dz=Math.max(r.z0-z,0,z-r.z1);return Math.sqrt(dx*dx+dz*dz)}
const LAKE={x:-95,z:62,r:30,y:5.2};
const RIVER={nodes:[[-28,-162],[-46,-120],[-60,-78],[-70,-35],[-82,8],[-92,40],[-104,90],[-124,134],[-146,178],[-170,226],[-190,262]],w:[3.6,4,4.4,4.8,5.2,5.5,5,5.6,6.2,7,8],y:[],depth:2.1};
function landMask(x,z){const dx=x-IC.x,dz=z-IC.z,r=Math.sqrt(dx*dx+dz*dz),a=Math.atan2(dz,dx);
  const coast=255+fbm(Math.cos(a)*2.2+5,Math.sin(a)*2.2+5,3)*48;return{land:smooth(coast+28,coast-40,r),r,coast}}
function Hnatural(x,z){
  const {land}=landMask(x,z);
  let h=7+fbm(x*0.0065,z*0.0065,4)*9+fbm(x*0.025+3,z*0.025,3)*2.2;
  const mm=smooth(-90,-200,z)*smooth(330,180,Math.hypot(x-IC.x,z-IC.z));
  if(mm>0){let mt=ridged(x*0.011,z*0.011,4)*64+fbm(x*0.004,z*0.004,3)*14+6;
    // terraced cliffs: flat ledges with steep rock faces between them
    const st=6.5,t=mt/st,f=t-Math.floor(t),rocky=smooth(0.1,0.45,fbm(x*0.02+9,z*0.02,2)+0.15);
    const terr=(Math.floor(t)+smooth(0.62,0.8,f))*st;mt=lerp(mt,terr,rocky*0.9);h+=mm*mt}
  // sea cliffs along the north-east
  const ne=smooth(0.2,0.8,Math.cos(Math.atan2(z-IC.z,x-IC.x)+0.9));
  h=lerp(-16,h,land)+ne*smooth(0.15,0.6,land)*(1-smooth(0.6,0.95,land))*14;
  return h}
// build the height grid
(function(){
  const n=GRID.n;
  for(let j=0;j<n;j++)for(let i=0;i<n;i++){const x=GRID.x0+i*GRID.cell,z=GRID.z0+j*GRID.cell;let h=Hnatural(x,z);
    const gd=rectDist(x,z,GROVE);if(gd<30){h=lerp(groveH(x,z),h,smooth(0,30,gd))}
    HG[j*n+i]=h}
  // river surface: follow the valley floor downstream, never rising
  const R_=RIVER,N=R_.nodes;const samp=(x,z)=>{const i=Math.round((x-GRID.x0)/GRID.cell),j=Math.round((z-GRID.z0)/GRID.cell);return HG[clamp(j,0,n-1)*n+clamp(i,0,n-1)]};
  let prev=1e9;for(let k=0;k<N.length;k++){let lo=1e9;const [x,z]=N[k];
    if(k>0){const [px,pz]=N[k-1];for(let s=0;s<=1;s+=0.05){const sx=lerp(px,x,s),sz=lerp(pz,z,s);for(let o=-6;o<=6;o+=3)lo=Math.min(lo,samp(sx+o,sz))}}else lo=samp(x,z);
    let y=Math.min(prev-0.2,lo-0.8);if(k===5)y=LAKE.y+0.25;if(k===6)y=Math.min(y,LAKE.y-0.1);if(k>=N.length-2)y=Math.min(y,-0.2);R_.y.push(y);prev=y}
  for(let k=6;k<N.length;k++)R_.y[k]=Math.min(R_.y[k],R_.y[k-1]-0.15);
  // carve lake and river channel
  for(let j=0;j<n;j++)for(let i=0;i<n;i++){const x=GRID.x0+i*GRID.cell,z=GRID.z0+j*GRID.cell;let h=HG[j*n+i];
    const ld=Math.hypot(x-LAKE.x,z-LAKE.z);
    if(ld<LAKE.r)h=Math.min(h,LAKE.y-7*Math.pow(1-(ld/LAKE.r)**2,0.6)-0.3);else if(ld<LAKE.r+22)h=Math.min(h,lerp(LAKE.y+0.3,h,smooth(LAKE.r,LAKE.r+22,ld)));
    const q=riverQuery(x,z);if(q){const w=q.w;if(q.d<w)h=Math.min(h,q.y-R_.depth*(1-(q.d/w)**2)-0.15);else if(q.d<w+12)h=Math.min(h,lerp(q.y+0.35,h,smooth(w,w+12,q.d)))}
    HG[j*n+i]=h}
})();
function riverQuery(x,z){const N=RIVER.nodes;let best=null;
  for(let k=0;k<N.length-1;k++){const [ax,az]=N[k],[bx,bz]=N[k+1];const ex=bx-ax,ez=bz-az,L2=ex*ex+ez*ez;let t=((x-ax)*ex+(z-az)*ez)/L2;t=clamp(t,0,1);
    const px=ax+ex*t,pz=az+ez*t,d=Math.hypot(x-px,z-pz);if(d>RIVER.w[k]+14)continue;
    if(!best||d<best.d){const L=Math.sqrt(L2);best={d,k,t,y:lerp(RIVER.y[k],RIVER.y[k+1],t),w:lerp(RIVER.w[k],RIVER.w[k+1],t),dx:ex/L,dz:ez/L,slope:(RIVER.y[k]-RIVER.y[k+1])/L}}}
  return best}
function H(x,z){const fx=(x-GRID.x0)/GRID.cell,fz=(z-GRID.z0)/GRID.cell,n=GRID.n;let i=Math.floor(fx),j=Math.floor(fz);
  if(i<0||j<0||i>=n-1||j>=n-1)return -16;const u=fx-i,w=fz-j,o=j*n+i;
  return(HG[o]*(1-u)+HG[o+1]*u)*(1-w)+(HG[o+n]*(1-u)+HG[o+n+1]*u)*w}
function Hn(x,z,out){const e=0.6;return out.set(H(x-e,z)-H(x+e,z),2*e,H(x,z-e)-H(x,z+e)).normalize()}
const _tn=new V();
function matAt(x,z){const h=H(x,z);Hn(x,z,_tn);const w=waterInfo(x,z);
  if(_tn.y<0.72||h>48)return'rock';if(w.y>-1e8&&h<w.y+0.6)return w.kind==='ocean'?'sand':'mud';if(h<2.6&&landMask(x,z).land<0.7)return'sand';return'grass'}
/* ----- water bodies: surface height + current at a point ----- */
const _wi={y:-1e9,kind:'',cur:new V(),fresh:true};
function oceanWave(x,z,t){return 0.16*Math.sin(x*0.09+t*1.1)+0.11*Math.sin(z*0.13-t*0.9+1.3)+0.06*Math.sin((x+z)*0.31+t*1.9)}
function waterInfo(x,z,o=_wi){o.y=-1e9;o.kind='';o.cur.set(0,0,0);o.fresh=true;
  const q=riverQuery(x,z);
  if(q&&q.d<q.w+0.6){o.y=q.y;o.kind='river';const sp=clamp(0.7+q.slope*28,0.5,4.5)*(1-0.65*(q.d/q.w)**2);o.cur.set(q.dx*sp,0,q.dz*sp);o.slope=q.slope;return o}
  const ld=Math.hypot(x-LAKE.x,z-LAKE.z);if(ld<LAKE.r+3){o.y=LAKE.y;o.kind='lake';o.cur.set(-(z-LAKE.z)/ld*0.12,0,(x-LAKE.x)/ld*0.12);return o}
  const pd=Math.hypot(x-POND.x,z-POND.z);if(pd<POND.r+0.6){o.y=POND_Y;o.kind='pond';return o}
  if(H(x,z)<1.2){o.y=oceanWave(x,z,gameTime);o.kind='ocean';o.fresh=false;
    const t=gameTime;o.cur.set(0.16*0.09*1.1*Math.cos(x*0.09+t*1.1)*6+0.05,0,0.11*0.13*0.9*Math.cos(z*0.13-t*0.9+1.3)*6);return o}
  return o}
const inGrove=(x,z,m=0)=>rectDist(x,z,GROVE)<=m;

/* ----- terrain mesh ----- */
let terrainMesh;
function buildTerrain(){
  const stride=S.quality==='high'?1:2,n=GRID.n,m=Math.floor((n-1)/stride)+1;
  const pos=new Float32Array(m*m*3),col=new Float32Array(m*m*3),uv=new Float32Array(m*m*2),idx=[];const c=new THREE.Color(),nn=new V();
  for(let j=0;j<m;j++)for(let i=0;i<m;i++){const gi=i*stride,gj=j*stride,x=GRID.x0+gi*GRID.cell,z=GRID.z0+gj*GRID.cell,h=HG[gj*n+gi],k=j*m+i;
    pos[k*3]=x;pos[k*3+1]=h;pos[k*3+2]=z;uv[k*2]=x/GRID.size*1;uv[k*2+1]=z/GRID.size*1;
    Hn(x,z,nn);const w=waterInfo(x,z),land=landMask(x,z).land,nz=fbm(x*0.05,z*0.05,2),rk=smooth(0.82,0.62,nn.y);
    let r=0.30+nz*0.05,g=0.44+nz*0.06,b=0.17;                                  // grass
    if(fbm(x*0.02+40,z*0.02,2)>0.25){r=lerp(r,0.42,0.6);g=lerp(g,0.36,0.6);b=lerp(b,0.22,0.6)}   // dirt patches
    if(h<3&&land<0.75){const s=smooth(3,1.2,h);r=lerp(r,0.86,s);g=lerp(g,0.77,s);b=lerp(b,0.58,s)}  // beach sand
    if(w.y>-1e8&&w.kind!=='ocean'&&h<w.y+1){const s=smooth(w.y+1,w.y-0.2,h);r=lerp(r,0.33,s);g=lerp(g,0.28,s);b=lerp(b,0.2,s)} // mud banks
    if(h<0){const s=smooth(0,-4,h);r=lerp(r,0.62,s);g=lerp(g,0.58,s);b=lerp(b,0.46,s)}
    r=lerp(r,0.5+nz*0.06,rk);g=lerp(g,0.48+nz*0.05,rk);b=lerp(b,0.44+nz*0.04,rk);   // rock faces
    c.setRGB(r,g,b).convertSRGBToLinear();col[k*3]=c.r*2;col[k*3+1]=c.g*2;col[k*3+2]=c.b*2}
  for(let j=0;j<m-1;j++)for(let i=0;i<m-1;i++){const a=j*m+i,b=a+1,d=a+m,e=d+1;idx.push(a,d,b,b,d,e)}
  const g=new THREE.BufferGeometry();g.setAttribute('position',new THREE.BufferAttribute(pos,3));g.setAttribute('color',new THREE.BufferAttribute(col,3));g.setAttribute('uv',new THREE.BufferAttribute(uv,2));
  g.setIndex(idx);g.computeVertexNormals();
  const t=detailTex.clone();t.needsUpdate=true;t.repeat.set(GRID.size/4.5,GRID.size/4.5);
  terrainMesh=new THREE.Mesh(g,new THREE.MeshStandardMaterial({map:t,vertexColors:true,roughness:0.97,metalness:0}));terrainMesh.receiveShadow=true;scene.add(terrainMesh)}
buildTerrain();
