const sr=24000, clips=new Map()
let context=null, audition=null, voices=new Set()
function synth(i,midi=-1){
 const b=sounds[i],q=b.patch,isKey=midi>=0
 const bass=b.type==='Bass',mono=bass||b.type==='Lead',pluck=b.type==='Keys'
 const notes=isKey?[midi]:mono?(bass?[36,43,39,36]:[60,63,67,70]):[48,55,62,63,70]
 const length=isKey?1.7:3.3
 let seed=1
 const out=new Float32Array(sr*length)
 let ramp=.014+Math.pow(q[26]/100,1.6)*1.45,release=.08+q[32]*.012
 for(let j=0;j<notes.length;j++){
 let start=isKey?0:mono?j*.60:j*.122
 let hz=440*Math.pow(2,(notes[j]-69)/12)
 let hold=isKey?.78:mono?.45:j===4?1.64:1.9
 let weight=1/Math.pow(1+j*.12,.65),a=0,z=0
 
 for(let k=0;k<sr*Math.min(length-start,hold+release);k++){
 let t=k/sr,env=Math.min(1,t/ramp)*(.03+.97*Math.exp(-Math.max(0,t-ramp)*(pluck?4.1:bass?1.23:.22)))*Math.pow(1-Math.max(0,t-hold)/release,2)
 const phase=t*hz+(q[10]?.04:0)*Math.sin(6.283185*t*(.17+q[34]*.006)+j)
 const lfo=.5+.5*Math.sin(t*(.4+q[15]*.095)+.13*j)
 let raw=0
 if(q[3]){
 let width=q[3]===1?.5:q[3]===2?.25:.12+lfo*q[14]/125
 raw+=(phase%1<width?1-width:-width)*.7
 }
 if(q[4]){let u=(phase*(q[10]?1.003:1))%1;raw+=(2*u-1)*.52*(q[4]===1?1:q[4]===3?(u>.16+lfo*.55):q[4]===2?(u<.5||u>.75):(u*4%1>.5))}
 if(q[8]){seed=(seed*16807)%2147483647;raw+=q[8]*.2*(seed/1073741823.5-1)}
 raw+=q[7]*.104*(phase*.5%1>.5?-1:1)
 let cutoff=130*Math.pow(2,q[16]/23)*(1+1.7*q[19]/90*Math.exp(-t*5))
 const f=1-Math.exp(-6.283185*cutoff/sr)
 a+=f*(raw-a);z+=f*(a-z)
 let idx=Math.round(start*sr)+k
 if(idx<out.length)out[idx]+=env*weight*z
 }
 }
 let peak=.01
 for(let k=0;k<out.length;k++)peak=Math.max(peak,Math.abs(out[k]))
 for(let k=0;k<out.length;k++)out[k]*=.37/peak*Math.min(1,(out.length-k)/1400)
 return out
}
function clip(i){if(!clips.has(i))clips.set(i,synth(i));return clips.get(i)}
function trace(x,y,w,h,i){
 let data=clip(i);pos(x,y)
 for(let k=0;k<=4;k++)line(0,h*k/4,w,h*k/4,k===2?fine:light,.65)
 for(let k=0;k<=12;k++)line(w*k/12,0,w*k/12,h,light,.65)
 let n=124
 for(let j=0;j<n;j++){let v=0
 for(let k=Math.floor(data.length*j/n);k<data.length*(j+1)/n;k++)v=Math.max(v,Math.abs(data[k]))
 let a=Math.max(.45,v*h*1.25)
 let xx=w*(j+.5)/n
 line(xx,h/2-a,xx,h/2+a,playing===i?accent:C,1.28)
 }
 end()
}
function stopAll(){
 for(let src of voices){try{src.stop()}catch{}}
 voices.clear();playing=-1;audition=null
}
function note(i,midi=-1){
 if(i<0)return
 try{
 context??=new (window.AudioContext||window.webkitAudioContext)()
 if(context.state!=='running')context.resume().catch(()=>{soundError=true;stopAll();paint()})
 if(midi<0||playing!==-1)stopAll()
 if(voices.size>=6){let old=voices.values().next().value;voices.delete(old);old.stop()}
 let data=midi<0?clip(i):synth(i,midi)
 let buf=context.createBuffer(1,data.length,sr);buf.getChannelData(0).set(data)
 let src=context.createBufferSource();src.buffer=buf
 let atten=context.createGain();atten.gain.value=midi<0?.72:.38
 src.connect(atten);atten.connect(context.destination)
 src.onended=()=>{voices.delete(src);if(audition===src){playing=-1;audition=null;paint()}}
 src.start();voices.add(src);soundError=false
 if(midi<0){playing=i;audition=src}
 }catch{soundError=true;stopAll()}
}
function browserAct(h){
 const i=h.id
 if(h.action!=='preview'&&h.action!=='star')stopAll()
 switch(h.action){
 case 'showkeys':browseKeys=!browseKeys;if(browseKeys&&collection>2)collection=0;fitList();keysDown.clear();break
 case 'cancel':if(confirmLoad)confirmLoad=false;else if(picker)picker='';else leaveBrowser(false);break
 case 'clear':query='';fitList();break
 case 'search':focusSearch();break
 case 'types':picker=picker?'':'type';break
 case 'type':picker='';kind=i;fitList();break
 case 'collection':collection=i;fitList();break
 case 'all':collection=0;query='';kind=0;fitList(loaded);break
 case 'pick':selected=i;break
 case 'star':if(stars.has(i))stars.delete(i);else stars.add(i);savePrefs();fitList();if(playing!==selected)stopAll();break
 case 'page':{let a=results(),n=perPage(),j=first+i*n;if(j>=0&&j<a.length){first=j;selected=a[j]}}break
 case 'preview':if(playing===selected)stopAll();else note(selected);break
 case 'load':case 'discard':leaveBrowser(true);break
 case 'keep':leaveBrowser(false);break
 }
}
