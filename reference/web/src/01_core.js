/* ================= basics ================= */
const V=THREE.Vector3,Q=THREE.Quaternion,D2R=Math.PI/180,TAU=Math.PI*2;
const clamp=(v,a,b)=>v<a?a:v>b?b:v,lerp=(a,b,t)=>a+(b-a)*t;
const smooth=(e0,e1,x)=>{x=clamp((x-e0)/(e1-e0),0,1);return x*x*(3-2*x)};
const $=id=>document.getElementById(id);
const COARSE=matchMedia('(pointer:coarse)').matches;
const store={get(k,d){try{const v=localStorage.getItem('ms3.'+k);return v?JSON.parse(v):d}catch(e){return d}},set(k,v){try{localStorage.setItem('ms3.'+k,JSON.stringify(v))}catch(e){}}};
const S=Object.assign({comfort:false,ghost:true,haptics:true,fov:78,sens:1,inv:false,stab:0.85,gripMode:'hold',assist:true,help:true,readout:'full',
  quality:COARSE?'low':'high',vol:0.7,dynFov:true,dayLen:20,freeTime:'cycle'},store.get('settings',{}));
const saveS=()=>store.set('settings',S);
const BEST=store.get('best',{});
const C=h=>new THREE.Color(h).convertSRGBToLinear();
let seed=7741;const R=()=>{seed|=0;seed=seed+0x6D2B79F5|0;let t=Math.imul(seed^seed>>>15,1|seed);t=t+Math.imul(t^t>>>7,61|t)^t;return((t^t>>>14)>>>0)/4294967296};
const AUDIT={teleports:0,steps:0,trusted:0,untrusted:0,maxCorr:0,spawns:0};
const EVENTS=[];let gameTime=0,evN=0;
function ev(type,data){EVENTS.push({n:++evN,t:+gameTime.toFixed(3),type,data:data||null});if(EVENTS.length>500)EVENTS.shift()}

/* ================= noise (deterministic value noise) ================= */
function hash2(x,z){let h=Math.imul(x|0,374761393)+Math.imul(z|0,668265263)|0;h=Math.imul(h^h>>>13,1274126177);return((h^h>>>16)>>>0)/4294967296}
function vnoise(x,z){const xi=Math.floor(x),zi=Math.floor(z),xf=x-xi,zf=z-zi,u=xf*xf*(3-2*xf),w=zf*zf*(3-2*zf);
  const a=hash2(xi,zi),b=hash2(xi+1,zi),c=hash2(xi,zi+1),d=hash2(xi+1,zi+1);return lerp(lerp(a,b,u),lerp(c,d,u),w)*2-1}
function fbm(x,z,o=4){let s=0,a=0.5,f=1,n=0;for(let i=0;i<o;i++){s+=a*vnoise(x*f+i*17.3,z*f-i*9.1);n+=a;a*=0.5;f*=2.03}return s/n}
function ridged(x,z,o=4){let s=0,a=0.5,f=1,n=0;for(let i=0;i<o;i++){const v=1-Math.abs(vnoise(x*f+i*31.7,z*f+i*7.9));s+=a*v*v;n+=a;a*=0.5;f*=2.1}return s/n}

/* ================= audio ================= */
const AU={ctx:null,
  init(){if(this.ctx){if(this.ctx.state==='suspended')this.ctx.resume();return}
    try{const AC=window.AudioContext||window.webkitAudioContext;const c=this.ctx=new AC();this.out=c.createGain();this.out.gain.value=S.vol;
      this.lp=c.createBiquadFilter();this.lp.type='lowpass';this.lp.frequency.value=20000;const cp=c.createDynamicsCompressor();cp.threshold.value=-14;cp.knee.value=12;cp.ratio.value=6;this.out.connect(this.lp).connect(cp).connect(c.destination);   // compressor: many overlapping effects never clip
      const len=c.sampleRate*2,buf=c.createBuffer(1,len,c.sampleRate),d=buf.getChannelData(0);let b=0;for(let i=0;i<len;i++){b=(b+0.02*(Math.random()*2-1))/1.02;d[i]=b*3.5}this.noise=buf;
      const wb=c.createBuffer(1,len,c.sampleRate),wd=wb.getChannelData(0);for(let i=0;i<len;i++)wd[i]=Math.random()*2-1;this.white=wb;
      const loop=(type,freq,g,white)=>{const s=c.createBufferSource();s.buffer=white?wb:buf;s.loop=true;const f=c.createBiquadFilter();f.type=type;f.frequency.value=freq;const a=c.createGain();a.gain.value=g;s.connect(f).connect(a).connect(this.out);s.start();return[a,f]};
      [this.amb]=loop('lowpass',420,0.06);[this.windG,this.windF]=loop('bandpass',900,0);[this.rainG]=loop('highpass',2500,0,true);[this.waterG,this.waterF]=loop('bandpass',500,0);
      [this.cicG,this.cicF]=loop('bandpass',5200,0,true);this.cicF.Q.value=9;{const l=c.createOscillator(),lg=c.createGain();l.frequency.value=23;lg.gain.value=0.5;l.connect(lg);this.cicAM=c.createGain();this.cicAM.gain.value=0.5;lg.connect(this.cicAM.gain);this.cicG.disconnect();this.cicG.connect(this.cicAM).connect(this.out);l.start()}
      this.nextFrog=c.currentTime+3;this.nextThunder=c.currentTime+20;this.nextBeat=0;this.nextBubble=0;
      this.nextBird=c.currentTime+1;this.nextBug=c.currentTime+2}catch(e){this.ctx=null}},
  vol(v){if(this.out)this.out.gain.value=v},
  tone(f,d,type,g,f2,delay,pan){const c=this.ctx;if(!c)return;const t=c.currentTime+(delay||0);const o=c.createOscillator(),a=c.createGain();o.type=type||'sine';o.frequency.setValueAtTime(f,t);if(f2)o.frequency.exponentialRampToValueAtTime(f2,t+d);
    a.gain.setValueAtTime(0.0001,t);a.gain.exponentialRampToValueAtTime(g||0.15,t+0.012);a.gain.exponentialRampToValueAtTime(0.0001,t+d);let n=o.connect(a);if(pan&&c.createStereoPanner){const p=c.createStereoPanner();p.pan.value=clamp(pan,-1,1);n=n.connect(p)}n.connect(this.out);o.start(t);o.stop(t+d+0.05)},
  burst(d,freq,g,type,white){const c=this.ctx;if(!c)return;const t=c.currentTime,s=c.createBufferSource();s.buffer=white?this.white:this.noise;const f=c.createBiquadFilter();f.type=type||'lowpass';f.frequency.value=freq;const a=c.createGain();a.gain.setValueAtTime(g,t);a.gain.exponentialRampToValueAtTime(0.0001,t+d);s.connect(f).connect(a).connect(this.out);s.start(t,Math.random());s.stop(t+d+0.05)},
  // filtered noise: duration, filter type, freq (-> f2 sweep), Q, gain, delay, pan
  nz(d,type,f,q,g,f2,delay,pan){const c=this.ctx;if(!c)return;const t=c.currentTime+(delay||0),s=c.createBufferSource();s.buffer=type==='highpass'||f>2000?this.white:this.noise;
    const fl=c.createBiquadFilter();fl.type=type;fl.frequency.setValueAtTime(f,t);if(f2)fl.frequency.exponentialRampToValueAtTime(f2,t+d);fl.Q.value=q||1;
    const a=c.createGain();a.gain.setValueAtTime(0.0001,t);a.gain.exponentialRampToValueAtTime(Math.max(0.0002,g),t+Math.min(0.012,d*0.2));a.gain.exponentialRampToValueAtTime(0.0001,t+d);
    let n=s.connect(fl).connect(a);if(pan&&c.createStereoPanner){const p=c.createStereoPanner();p.pan.value=clamp(pan,-1,1);n=n.connect(p)}n.connect(this.out);s.start(t,Math.random()*1.5);s.stop(t+d+0.05)},
  // wood / vine creak: a slow sawtooth buzz through a narrow resonance
  creak(g,f,d){const c=this.ctx;if(!c)return;const t=c.currentTime,o=c.createOscillator(),fl=c.createBiquadFilter(),a=c.createGain();o.type='sawtooth';
    o.frequency.setValueAtTime(f,t);o.frequency.linearRampToValueAtTime(f*0.78,t+d);fl.type='bandpass';fl.frequency.value=f*7;fl.Q.value=7;
    a.gain.setValueAtTime(0.0001,t);a.gain.linearRampToValueAtTime(g,t+d*0.3);a.gain.exponentialRampToValueAtTime(0.0001,t+d);o.connect(fl).connect(a).connect(this.out);o.start(t);o.stop(t+d+0.05)},
  grab(){this.grip('branch',0.7)},
  // a hand or foot taking hold, by what it grabs
  grip(kind,f){f=clamp(f||0.6,0.3,1.4);const r=Math.random();
    if(kind==='rock'||kind==='cliff'){this.nz(0.06,'highpass',3200,0.8,0.16*f);this.tone(360+r*80,0.035,'triangle',0.05*f)}
    else if(kind==='vine'){this.nz(0.28,'bandpass',3800,0.6,0.07*f);this.creak(0.05*f,95+r*30,0.35)}
    else if(kind==='palm'){this.nz(0.09,'bandpass',1100,1.4,0.2*f);this.tone(170,0.06,'sine',0.08*f,120)}
    else if(kind==='stem'){this.nz(0.16,'bandpass',2600,0.8,0.12*f)}
    else{this.tone(150+r*40,0.1,'sine',0.16*f,90);this.nz(0.05,'bandpass',1500,1,0.18*f);this.nz(0.22,'bandpass',4300,0.6,0.05*f,0,0.03)}},
  release(){this.nz(0.08,'bandpass',2800,0.8,0.04)},
  // one footfall, by surface
  step(kind,sp,pan){const g=clamp(0.05+sp*0.025,0.05,0.2),r=Math.random();
    if(kind==='rock'){this.nz(0.035,'bandpass',2400+r*900,1.2,g*0.8,0,0,pan);this.tone(250+r*80,0.04,'triangle',g*0.25,180,0,pan)}
    else if(kind==='wood'||kind==='branch'){this.tone(185+r*40,0.07,'triangle',g*0.55,140,0,pan);this.nz(0.05,'bandpass',900,2,g*0.4,0,0,pan)}
    else if(kind==='sand'){this.nz(0.1,'highpass',2600,0.7,g*0.55,0,0,pan)}
    else if(kind==='mud'){this.nz(0.13,'lowpass',520,1,g*0.9,0,0,pan);this.tone(85,0.09,'sine',g*0.3,60,0,pan)}
    else if(kind==='water'){this.nz(0.16,'bandpass',1300,0.8,g,700,0,pan)}
    else{this.nz(0.06,'lowpass',380,1,g,0,0,pan);this.nz(0.09,'bandpass',3300,0.8,g*0.3,0,0,pan)}},
  whoosh(sp){const g=clamp((sp-2)*0.04,0,0.22);if(g>0.01)this.nz(0.42,'bandpass',380,1.4,g,1300)},
  hup(){this.tone(590,0.08,'triangle',0.05,800);this.nz(0.06,'bandpass',1900,1,0.035)},
  call(){const b=400+Math.random()*90;for(let i=0;i<3;i++)this.tone(b*(1+i*0.06),0.17,'sine',0.07,b*1.3,i*0.2)},
  chatter(){for(let i=0;i<5;i++)this.tone(1500+Math.random()*700,0.04,'square',0.018,0,i*0.06)},
  paddle(under){this.nz(under?0.25:0.18,'bandpass',under?380:720,0.8,under?0.07:0.12,under?220:420)},
  bubble(){this.tone(280+Math.random()*500,0.06,'sine',0.045,900+Math.random()*700)},
  gasp(){this.nz(0.38,'bandpass',800,1,0.12,2300)},
  pick(type){if(type==='coconut'){this.tone(165,0.11,'sine',0.2,115);this.nz(0.05,'lowpass',800,1,0.18)}else if(type==='banana'){this.nz(0.03,'highpass',2600,1,0.22);this.tone(880,0.03,'square',0.03)}else this.nz(0.06,'bandpass',1500,1,0.1)},
  throwS(){this.nz(0.25,'bandpass',600,1.4,0.12,1800)},
  flutter(pan){for(let i=0;i<7;i++)this.nz(0.035,'bandpass',1100+Math.random()*300,1,0.06,0,i*0.045,pan)},
  heartbeat(){this.tone(56,0.13,'sine',0.28,44);this.tone(50,0.12,'sine',0.2,40,0.2)},
  thunder(){this.nz(3.2,'lowpass',260,0.7,0.5,70,0.2);this.nz(0.5,'lowpass',900,0.7,0.25,200)},
  frog(pan){const f=230+Math.random()*80;this.tone(f,0.09,'square',0.02,f*0.8,0,pan);this.tone(f,0.09,'square',0.02,f*0.8,0.16,pan)},
  leap(){this.burst(0.3,800,0.2,'bandpass')},
  crack(){this.burst(0.06,3000,0.5,'highpass',true);this.tone(220,0.09,'square',0.08,120)},
  breakNut(){this.burst(0.18,2200,0.6,'highpass',true);this.burst(0.5,700,0.35,'bandpass',true)},
  thud(s){this.burst(0.14,240,Math.min(0.7,0.1+s*0.05));this.tone(110,0.1,'sine',Math.min(0.3,s*0.03),60)},
  splash(s){this.burst(0.5+s*0.05,1200,Math.min(0.7,0.15+s*0.06),'bandpass',true)},
  eat(){for(let i=0;i<3;i++)this.burst(0.05,1800,0.18,'bandpass',true);this.tone(300,0.06,'triangle',0.05,0,0.2)},
  drink(){for(let i=0;i<4;i++)this.tone(420+i*30,0.07,'sine',0.08,300,i*0.18)},
  slip(){this.tone(900,0.25,'sawtooth',0.07,200);this.burst(0.3,300,0.4)},
  hurt(){this.tone(520,0.18,'sawtooth',0.12,260);this.tone(700,0.14,'square',0.05,400,0.05)},
  growl(pan){this.tone(70,0.9,'sawtooth',0.12,55,0,pan);this.burst(0.9,200,0.25)},
  screech(pan){this.tone(2600,0.5,'sawtooth',0.07,1700,0,pan)},
  croc(){this.burst(0.25,150,0.5);this.tone(60,0.3,'square',0.1,40)},
  banana(){this.tone(880,0.12,'triangle',0.18);this.tone(1320,0.22,'triangle',0.18,0,0.09)},
  ring(){this.tone(660,0.15,'triangle',0.15);this.tone(990,0.25,'triangle',0.15,0,0.07)},
  ui(){this.tone(560,0.05,'sine',0.06)},sel(){this.tone(860,0.08,'triangle',0.11)},
  land(s,kind){this.thud(s);if(kind==='rock')this.nz(0.05,'highpass',3000,0.8,Math.min(0.3,s*0.025));else if(kind==='wood'||kind==='branch')this.tone(170,0.09,'triangle',Math.min(0.25,s*0.02),120);else if(kind==='sand')this.nz(0.14,'highpass',2400,0.7,Math.min(0.25,s*0.02));else if(kind==='water')this.splash(s*0.4)},
  win(){[523,659,784,1046].forEach((f,i)=>this.tone(f,0.28,'triangle',0.16,0,i*0.11))},
  fail(){this.tone(320,0.5,'sawtooth',0.07,140)},
  update(speed,night,rain,under,waterNear,x){const c=this.ctx;if(!c)return;const t=c.currentTime;x=x||{};
    // wind: rushing air when moving fast, plus breeze that grows with height above the ground (canopy, cliffs)
    this.windG.gain.setTargetAtTime(Math.min(0.45,Math.max(0,speed-2.5)*0.055+clamp((x.alt||0)-4,0,40)*0.0025),t,0.1);
    this.cicG.gain.setTargetAtTime(!night&&!under&&!rain?0.022*(x.jungle||0):0,t,0.8);
    if(under&&t>this.nextBubble){this.nextBubble=t+0.15+Math.random()*0.6;this.bubble()}
    if(night&&waterNear>0.2&&t>this.nextFrog){this.nextFrog=t+0.6+Math.random()*2.5;this.frog(Math.random()*1.6-0.8)}
    if(rain>0.7&&t>this.nextThunder){this.nextThunder=t+15+Math.random()*40;this.thunder()}
    if(x.health!==undefined&&x.health<0.3&&t>this.nextBeat){this.nextBeat=t+(x.health<0.15?0.55:0.8);this.heartbeat()}this.windF.frequency.setTargetAtTime(600+speed*130,t,0.1);
    this.rainG.gain.setTargetAtTime(rain*0.12,t,0.5);this.waterG.gain.setTargetAtTime(waterNear*0.08,t,0.4);
    this.lp.frequency.setTargetAtTime(under?600:20000,t,0.05);
    if(t>this.nextBird&&!night){this.nextBird=t+1.4+Math.random()*4.6;const base=1800+Math.random()*2400,n=2+(Math.random()*4|0),pan=Math.random()*1.6-0.8;for(let i=0;i<n;i++)this.tone(base*(1+Math.random()*0.15),0.06+Math.random()*0.06,'sine',0.03,base*(1.25+Math.random()*0.3),i*0.1,pan)}
    if(t>this.nextBug&&night){this.nextBug=t+0.25+Math.random()*0.5;this.tone(4200+Math.random()*600,0.04,'square',0.012,0,0,Math.random()*2-1)}}
};
// count every effect that actually reaches the audio graph (shown in telemetry so tests can verify sound)
AU.counts={};for(const k of ['step','grip','release','whoosh','creak','hup','call','chatter','paddle','bubble','gasp','pick','throwS','flutter','heartbeat','thunder','frog','land','splash','leap','eat','drink','crack','breakNut','slip','hurt','growl','screech','croc','banana','ring','win','fail']){const f=AU[k];AU[k]=function(...a){if(this.ctx&&this.ctx.state!=='closed')AU.counts[k]=(AU.counts[k]||0)+1;return f.apply(this,a)}}

/* ================= renderer & scene ================= */
const canvas=$('gl');
const renderer=new THREE.WebGLRenderer({canvas,antialias:true,powerPreference:'high-performance'});
renderer.outputEncoding=THREE.sRGBEncoding;renderer.toneMapping=THREE.ACESFilmicToneMapping;renderer.toneMappingExposure=1;
renderer.shadowMap.enabled=true;renderer.shadowMap.type=THREE.PCFSoftShadowMap;
const scene=new THREE.Scene();
scene.fog=new THREE.FogExp2(C(0xc9dfcf),0.006);
const camera=new THREE.PerspectiveCamera(S.fov,1,0.035,2600);camera.rotation.order='YXZ';
const hemi=new THREE.HemisphereLight(C(0xd4ecff),C(0x3a4a22),0.6);scene.add(hemi);
const sun=new THREE.DirectionalLight(C(0xffe3b8),2.0);
sun.castShadow=true;{const sc=sun.shadow.camera;sc.left=-30;sc.right=30;sc.top=30;sc.bottom=-30;sc.near=1;sc.far=260;sun.shadow.bias=-0.0004;sun.shadow.normalBias=0.045}
scene.add(sun);scene.add(sun.target);
function resize(){const w=innerWidth,h=innerHeight;renderer.setSize(w,h,false);camera.aspect=w/h;camera.updateProjectionMatrix();$('rotate').classList.toggle('need',h>w*1.05)}
addEventListener('resize',resize);

/* ================= physical sky (Preetham analytic daylight, after zz85/Upitis/Wallner, three.js MIT) + clouds + moon ================= */
const SKY_U={sunPosition:{value:new V(0,1,0)},moonDir:{value:new V(0,-1,0)},rayleigh:{value:1.6},turbidity:{value:3.2},mieCoefficient:{value:0.005},mieDirectionalG:{value:0.8},
  up:{value:new V(0,1,0)},skyGain:{value:0.42},nightCol:{value:new V(0.004,0.007,0.016)},time:{value:0},cover:{value:0.45},sunCol:{value:new V(1,1,1)},ambCol:{value:new V(0.5,0.6,0.7)},moonVis:{value:0}};
const skyMat=new THREE.ShaderMaterial({side:THREE.BackSide,depthWrite:false,fog:false,uniforms:SKY_U,
vertexShader:`uniform vec3 sunPosition;uniform float rayleigh,turbidity,mieCoefficient;uniform vec3 up;
varying vec3 vWorldPosition,vSunDirection,vBetaR,vBetaM;varying float vSunfade,vSunE;
const float e=2.718281828;const float pi=3.141592653589793;
const vec3 totalRayleigh=vec3(5.804542996261093E-6,1.3562911419845635E-5,3.0265902468824876E-5);
const vec3 MieConst=vec3(1.8399918514433978E14,2.7798023919660528E14,4.0790479543861094E14);
const float cutoffAngle=1.6110731556870734;const float steepness=1.5;const float EE=1000.0;
float sunIntensity(float zc){zc=clamp(zc,-1.,1.);return EE*max(0.,1.-pow(e,-((cutoffAngle-acos(zc))/steepness)));}
vec3 totalMie(float T){float c=(0.2*T)*10E-18;return 0.434*c*MieConst;}
void main(){vec4 wp=modelMatrix*vec4(position,1.);vWorldPosition=wp.xyz-cameraPosition;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);gl_Position.z=gl_Position.w;
 vSunDirection=normalize(sunPosition);vSunE=sunIntensity(dot(vSunDirection,up));vSunfade=1.-clamp(1.-exp(sunPosition.y/450000.),0.,1.);
 float rc=rayleigh-(1.-vSunfade);vBetaR=totalRayleigh*rc;vBetaM=totalMie(turbidity)*mieCoefficient;}`,
fragmentShader:`varying vec3 vWorldPosition,vSunDirection,vBetaR,vBetaM;varying float vSunfade,vSunE;
uniform float mieDirectionalG,skyGain,time,cover,moonVis;uniform vec3 up,nightCol,sunCol,ambCol,moonDir;
const float pi=3.141592653589793;const float rayleighZenithLength=8.4E3;const float mieZenithLength=1.25E3;
const float sunAngularDiameterCos=0.99995667694;
float rPh(float c){return 0.0596831*(1.+c*c);}float hg(float c,float g){float g2=g*g;return 0.0795775*((1.-g2)/pow(1.-2.*g*c+g2,1.5));}
float h21(vec2 p){p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
float vn(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h21(i),h21(i+vec2(1,0)),f.x),mix(h21(i+vec2(0,1)),h21(i+vec2(1,1)),f.x),f.y);}
float fb(vec2 p){float s=0.,a=.5;for(int i=0;i<5;i++){s+=a*vn(p);p=p*2.03+vec2(1.7,9.2);a*=.5;}return s;}
void main(){vec3 dir=normalize(vWorldPosition);vec3 d2=dir;d2.y=max(d2.y,0.);d2=normalize(d2+vec3(0,0.0001,0));
 float za=acos(max(0.,dot(up,d2)));float inv=1./(cos(za)+0.15*pow(93.885-((za*180.)/pi),-1.253));
 vec3 Fex=exp(-(vBetaR*rayleighZenithLength*inv+vBetaM*mieZenithLength*inv));
 float ct=dot(d2,vSunDirection);vec3 bR=vBetaR*rPh(ct*0.5+0.5),bM=vBetaM*hg(ct,mieDirectionalG);
 vec3 Lin=pow(vSunE*((bR+bM)/(vBetaR+vBetaM))*(1.-Fex),vec3(1.5));
 Lin*=mix(vec3(1.),pow(vSunE*((bR+bM)/(vBetaR+vBetaM))*Fex,vec3(.5)),clamp(pow(1.-dot(up,vSunDirection),5.),0.,1.));
 vec3 L0=vec3(0.1)*Fex;float ctr=dot(dir,vSunDirection);L0+=(vSunE*19000.*Fex)*smoothstep(sunAngularDiameterCos,sunAngularDiameterCos+0.00002,ctr)*step(0.,dir.y);
 vec3 col=(Lin+L0)*0.04+vec3(0.,0.0003,0.00075);col=pow(col,vec3(1./(1.2+1.2*vSunfade)))*skyGain;
 col+=nightCol*(1.+2.*pow(max(0.,1.-dir.y),3.));
 float md=dot(dir,normalize(moonDir));col+=vec3(0.9,0.92,1.)*smoothstep(0.99955,0.9997,md)*moonVis*1.2+vec3(0.15,0.17,0.25)*pow(max(md,0.),300.)*moonVis*0.25;
 if(dir.y>0.005){vec2 uv=dir.xz/(dir.y+0.06)*0.9+vec2(time*0.004,time*0.0015);float n=fb(uv*1.3);float cl=smoothstep(1.-cover,1.-cover+0.32,n)*smoothstep(0.005,0.12,dir.y);
  float lit=0.55+0.45*clamp(dot(dir,vSunDirection)*0.5+0.5,0.,1.);vec3 cc=ambCol*0.9+sunCol*lit*0.75*smoothstep(-0.05,0.1,vSunDirection.y);cc*=mix(1.,0.55,smoothstep(0.55,0.95,cover));
  col=mix(col,cc,cl*0.92);}
 if(dir.y<0.){col=mix(col,ambCol*0.35,clamp(-dir.y*6.,0.,1.));}
 gl_FragColor=vec4(col,1.);
 #include <tonemapping_fragment>
 #include <encodings_fragment>
}`});
const sky=new THREE.Mesh(new THREE.SphereGeometry(1200,40,20),skyMat);sky.frustumCulled=false;sky.renderOrder=-1;scene.add(sky);
const stars=(()=>{const n=1800,g=new THREE.BufferGeometry(),p=new Float32Array(n*3),s=new Float32Array(n);
  for(let i=0;i<n;i++){const u=R()*2-1,a=R()*TAU,r=Math.sqrt(1-u*u);p[i*3]=Math.cos(a)*r*1100;p[i*3+1]=Math.abs(u)*1100;p[i*3+2]=Math.sin(a)*r*1100;s[i]=0.5+R()*R()*3}
  g.setAttribute('position',new THREE.BufferAttribute(p,3));g.setAttribute('sz',new THREE.BufferAttribute(s,1));
  const m=new THREE.ShaderMaterial({transparent:true,depthWrite:false,fog:false,uniforms:{vis:{value:0},time:{value:0}},
    vertexShader:'attribute float sz;uniform float time;varying float tw;void main(){vec4 mv=modelViewMatrix*vec4(position,1.);gl_Position=projectionMatrix*mv;tw=0.65+0.35*sin(time*3.+position.x*0.37+position.z*0.11);gl_PointSize=sz;}',
    fragmentShader:'uniform float vis;varying float tw;void main(){vec2 c=gl_PointCoord-0.5;float a=smoothstep(0.5,0.,length(c));gl_FragColor=vec4(vec3(1.,0.97,0.92),a*vis*tw);}'});
  const pts=new THREE.Points(g,m);pts.frustumCulled=false;scene.add(pts);return pts})();

/* ================= time of day & sunlight physics ================= */
const TOD={h:9.5,rain:0,cover:0.45,coverT:0.45,sunDir:new V(),moonDir:new V(),sunCol:new THREE.Color(),sunI:0,elev:0,night:0,exposure:1,expT:1,shade:0};
const LAT=10*D2R;
// Rayleigh (Bucholtz) + tropical aerosol optical depths at 680/550/450nm
const TAU_EXT=[0.0407+0.165,0.0973+0.218,0.2219+0.282];
const T_ZEN=TAU_EXT.map(t=>Math.exp(-t));
function sunVector(h,out){const H=(h-12)/24*TAU,decl=-4*D2R;const e=-Math.cos(decl)*Math.sin(H),n=Math.sin(decl)*Math.cos(LAT)-Math.cos(decl)*Math.cos(H)*Math.sin(LAT),u=Math.sin(decl)*Math.sin(LAT)+Math.cos(decl)*Math.cos(H)*Math.cos(LAT);return out.set(e,u,-n).normalize()}
const _hc=new THREE.Color(),_fgc=new THREE.Color(),_ac=new THREE.Color();
function updateSky(dt,camPos,shade,underDepth){
  sunVector(TOD.h,TOD.sunDir);TOD.moonDir.copy(TOD.sunDir).negate().applyAxisAngle(new V(0,0,1),0.25).normalize();
  const el=Math.asin(clamp(TOD.sunDir.y,-1,1));TOD.elev=el/D2R;
  // air mass (Kasten & Young 1989) -> wavelength dependent transmittance of the direct beam
  const zdeg=90-TOD.elev,m=zdeg<89.5?1/(Math.cos(zdeg*D2R)+0.50572*Math.pow(96.07995-zdeg,-1.6364)):38;
  const T=TAU_EXT.map((t,i)=>Math.exp(-t*m)/T_ZEN[i]);
  const above=smooth(-1.2,1.5,TOD.elev);
  TOD.sunCol.setRGB(T[0],T[1]*0.985,T[2]*0.955);const lum=0.2126*T[0]+0.7152*T[1]+0.0722*T[2];
  TOD.coverT=clamp(TOD.coverT,0,1);TOD.cover+=(TOD.coverT-TOD.cover)*Math.min(1,dt*0.2);const cloudDim=1-0.65*smooth(0.55,0.95,TOD.cover);
  TOD.sunI=2.7*above*Math.min(1,lum*1.15)*cloudDim;
  TOD.night=1-smooth(-12,-2,TOD.elev);
  const moonUp=smooth(-2,6,Math.asin(clamp(TOD.moonDir.y,-1,1))/D2R);
  // sky ambient: Rayleigh blue scaled by solar elevation, warmed at twilight
  const day=smooth(-6,20,TOD.elev),tw=smooth(-8,2,TOD.elev)*(1-smooth(2,14,TOD.elev));
  _hc.setRGB(lerp(0.012,0.42,day)+tw*0.30,lerp(0.016,0.56,day)+tw*0.16,lerp(0.035,0.82,day)+tw*0.06);
  _ac.copy(_hc).multiplyScalar(0.55+0.45*cloudDim);
  hemi.color.copy(_ac);hemi.groundColor.setRGB(0.10+0.2*day,0.12+0.2*day,0.06+0.08*day).multiplyScalar(cloudDim*0.8+0.2);
  hemi.intensity=lerp(0.18,0.75,day)*(1-0.25*shade);
  // direct light: sun by day, moon by night (one shadowed light)
  if(TOD.sunI>0.02){sun.color.copy(TOD.sunCol);sun.intensity=TOD.sunI;sun.userData.dir=TOD.sunDir}
  else{sun.color.setRGB(0.55,0.65,0.95);sun.intensity=0.16*moonUp*(1-TOD.cover*0.7);sun.userData.dir=TOD.moonDir}
  // fog = horizon radiance
  _fgc.copy(_hc).lerp(TOD.sunCol,0.25*tw).multiplyScalar(lerp(0.12,1.15,day)+tw*0.3);
  _fgc.lerp(new THREE.Color(0.45,0.47,0.5),TOD.rain*0.6);
  scene.fog.color.copy(_fgc);scene.fog.density=0.0042+0.006*TOD.rain+0.002*TOD.night;
  if(underDepth>0){const k=Math.exp(-underDepth*0.25)*(0.25+0.75*day);scene.fog.color.setRGB(0.02*k,0.16*k,0.18*k);scene.fog.density=0.11+underDepth*0.01}
  // sky uniforms
  SKY_U.sunPosition.value.copy(TOD.sunDir).multiplyScalar(450000);SKY_U.moonDir.value.copy(TOD.moonDir);SKY_U.moonVis.value=moonUp*TOD.night;
  SKY_U.turbidity.value=3.2+TOD.rain*6;SKY_U.cover.value=TOD.cover;SKY_U.time.value=gameTime+TOD.h*500;
  SKY_U.sunCol.value.set(TOD.sunCol.r,TOD.sunCol.g,TOD.sunCol.b).multiplyScalar(above*0.9+0.05);SKY_U.ambCol.value.set(_ac.r,_ac.g,_ac.b);
  stars.material.uniforms.vis.value=TOD.night*(1-TOD.cover*0.8);stars.material.uniforms.time.value=gameTime;
  // eye adaptation: estimate illuminance at the eye, adapt exposure (fast when brightening, slower when darkening)
  const E=TOD.sunI*(1-shade*0.85)*Math.max(0.2,TOD.sunDir.y)+hemi.intensity*0.9*(1-shade*0.4)+sun.intensity*(TOD.sunI>0.02?0:1)*2;
  let tgt=clamp(Math.pow(2.2/(E+0.05),0.55),0.62,3.6);if(underDepth>0)tgt*=1.25;
  TOD.expT=tgt;const k=tgt<TOD.exposure?2.5:0.9;TOD.exposure+=(tgt-TOD.exposure)*Math.min(1,dt*k);renderer.toneMappingExposure=TOD.exposure;
  sky.position.copy(camPos);stars.position.copy(camPos);
}
const hhmm=h=>{h=((h%24)+24)%24;const H=Math.floor(h),M=Math.floor((h-H)*60);return String(H).padStart(2,'0')+':'+String(M).padStart(2,'0')};

/* ================= procedural textures ================= */
function ctex(w,h,draw,srgb=true){const c=document.createElement('canvas');c.width=w;c.height=h;draw(c.getContext('2d'),w,h);const t=new THREE.CanvasTexture(c);t.wrapS=t.wrapT=THREE.RepeatWrapping;if(srgb)t.encoding=THREE.sRGBEncoding;t.anisotropy=renderer.capabilities.getMaxAnisotropy();return t}
const barkTex=ctex(128,256,(g,w,h)=>{g.fillStyle='#6e4b33';g.fillRect(0,0,w,h);
  for(let i=0;i<90;i++){const x=R()*w,lw=1+R()*4,dk=R()<0.6;g.strokeStyle=dk?`rgba(40,24,14,${0.25+R()*0.4})`:`rgba(160,120,85,${0.12+R()*0.2})`;g.lineWidth=lw;g.beginPath();let xx=x;g.moveTo(xx,0);for(let y=0;y<=h;y+=16){xx+=(R()-0.5)*5;g.lineTo(xx,y)}g.stroke()}
  for(let i=0;i<6;i++){g.fillStyle='rgba(35,20,12,.5)';g.beginPath();g.ellipse(R()*w,R()*h,3+R()*4,6+R()*8,0,0,TAU);g.fill()}
  for(let i=0;i<40;i++){g.fillStyle=`rgba(90,120,60,${R()*0.25})`;g.fillRect(R()*w,R()*h,2+R()*8,2+R()*10)}});
barkTex.repeat.set(2,3);
const palmTex=ctex(64,128,(g,w,h)=>{g.fillStyle='#8a7458';g.fillRect(0,0,w,h);for(let y=0;y<h;y+=9){g.fillStyle=`rgba(60,45,30,${0.5+R()*0.3})`;g.fillRect(0,y,w,2+R()*2);g.fillStyle='rgba(180,160,130,.25)';g.fillRect(0,y+3,w,1)}});
palmTex.repeat.set(2,6);
const detailTex=ctex(256,256,(g,w,h)=>{g.fillStyle='#808080';g.fillRect(0,0,w,h);
  for(let i=0;i<6000;i++){const x=R()*w,y=R()*h,v=90+R()*90|0;g.strokeStyle=`rgba(${v},${v},${v},${0.35+R()*0.5})`;g.lineWidth=1+R()*1.4;g.beginPath();g.moveTo(x,y);g.lineTo(x+(R()-0.5)*4,y-2-R()*5);g.stroke()}
  for(let i=0;i<300;i++){const v=60+R()*120|0;g.fillStyle=`rgba(${v},${v},${v},.35)`;g.beginPath();g.arc(R()*w,R()*h,1+R()*3,0,TAU);g.fill()}},false);
detailTex.repeat.set(160,160);
const rockTex=ctex(128,128,(g,w,h)=>{g.fillStyle='#8c8a82';g.fillRect(0,0,w,h);for(let i=0;i<900;i++){const v=100+R()*90|0;g.fillStyle=`rgba(${v},${v-4},${v-10},${0.2+R()*0.4})`;g.fillRect(R()*w,R()*h,1+R()*6,1+R()*3)}
  for(let i=0;i<20;i++){g.strokeStyle='rgba(50,48,44,.5)';g.lineWidth=1;g.beginPath();let x=R()*w,y=R()*h;g.moveTo(x,y);for(let k=0;k<5;k++){x+=(R()-0.5)*30;y+=(R()-0.5)*30;g.lineTo(x,y)}g.stroke()}
  for(let i=0;i<60;i++){g.fillStyle=`rgba(90,120,60,${R()*0.3})`;g.beginPath();g.arc(R()*w,R()*h,2+R()*5,0,TAU);g.fill()}});
const leafTex=ctex(128,128,(g,w,h)=>{g.clearRect(0,0,w,h);
  for(let i=0;i<26;i++){const x=12+R()*(w-24),y=12+R()*(h-24),a=R()*TAU,L=10+R()*14;g.save();g.translate(x,y);g.rotate(a);
    g.fillStyle=`hsl(${95+R()*30},${45+R()*20}%,${24+R()*18}%)`;g.beginPath();g.ellipse(0,0,L,L*0.42,0,0,TAU);g.fill();g.strokeStyle='rgba(20,40,10,.45)';g.lineWidth=1;g.beginPath();g.moveTo(-L,0);g.lineTo(L,0);g.stroke();g.restore()}});
const grassTex=ctex(64,64,(g,w,h)=>{for(let i=0;i<22;i++){const x=6+R()*(w-12);g.strokeStyle=`hsl(${80+R()*30},${40+R()*25}%,${25+R()*20}%)`;g.lineWidth=2+R()*2;g.beginPath();g.moveTo(x,h);g.quadraticCurveTo(x+(R()-0.5)*14,h*0.5,x+(R()-0.5)*20,h*(0.05+R()*0.3));g.stroke()}});
const frondTex=ctex(64,256,(g,w,h)=>{g.clearRect(0,0,w,h);g.strokeStyle='#5b6b2c';g.lineWidth=3;g.beginPath();g.moveTo(w/2,0);g.lineTo(w/2,h);g.stroke();
  for(let y=6;y<h-4;y+=5){const L=(w/2-3)*Math.sin(Math.PI*(0.15+0.85*y/h))*(0.85+R()*0.15);for(const sd of[-1,1]){g.strokeStyle=`hsl(${78+R()*16},${42+R()*14}%,${26+R()*12}%)`;g.lineWidth=3.2;g.beginPath();g.moveTo(w/2,y);g.quadraticCurveTo(w/2+sd*L*0.5,y+3,w/2+sd*L,y+12+R()*4);g.stroke()}}});
const bleafTex=ctex(128,256,(g,w,h)=>{g.clearRect(0,0,w,h);g.fillStyle='#3f7a2a';g.beginPath();g.ellipse(w/2,h/2,w*0.46,h*0.49,0,0,TAU);g.fill();
  for(let y=8;y<h-8;y+=5){g.strokeStyle=`rgba(${30+R()*20|0},${80+R()*30|0},30,.5)`;g.lineWidth=1;g.beginPath();g.moveTo(w/2,y);g.lineTo(w*0.06,y+14);g.moveTo(w/2,y);g.lineTo(w*0.94,y+14);g.stroke()}
  g.strokeStyle='#b9c97a';g.lineWidth=4;g.beginPath();g.moveTo(w/2,0);g.lineTo(w/2,h);g.stroke();
  g.globalCompositeOperation='destination-out';for(let i=0;i<7;i++){const y=20+R()*(h-40),sd=R()<0.5?-1:1;g.fillRect(w/2+sd*(6+R()*4)+(sd<0?-w:0),y,w,1.5)}});
const spotTex=ctex(128,128,(g,w,h)=>{g.fillStyle='#c48a3a';g.fillRect(0,0,w,h);for(let i=0;i<34;i++){const x=R()*w,y=R()*h,r=4+R()*5;g.strokeStyle='#2a1a0c';g.lineWidth=2.5;g.beginPath();for(let k=0;k<5;k++){const a=k/5*TAU+R()*0.5;g.arc(x+Math.cos(a)*r,y+Math.sin(a)*r,1.6,0,TAU)}g.stroke();g.fillStyle='rgba(120,70,20,.5)';g.beginPath();g.arc(x,y,r*0.6,0,TAU);g.fill()}});
const scaleTex=ctex(128,128,(g,w,h)=>{g.fillStyle='#4a5232';g.fillRect(0,0,w,h);for(let y=0;y<h;y+=8)for(let x=(y/8%2)*5;x<w;x+=10){g.fillStyle=`rgba(${30+R()*30|0},${38+R()*30|0},20,.9)`;g.fillRect(x,y,8,6)}});
