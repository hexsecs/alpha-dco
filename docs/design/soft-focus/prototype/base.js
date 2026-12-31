const C='#242622', M='#555954', bg='#f3f2eb', paper='#fffef8', muted='#e6e5dd', fine='#b8bbb3', accent='#ed4c20', ink='#212320', light='#d3d4cc', sans='Inter, Helvetica Neue, Arial, sans-serif', mono='DM Mono, Menlo, monospace'
let s='', outputs=[]
const add=v=>{s+=v+'\n'}
function start(W,H,Z,title,color=bg){
s='';add(`<svg xmlns="http://www.w3.org/2000/svg" width="${W*Z}" height="${H*Z}" viewBox="0 0 ${W} ${H}" fill="none"><title>${xmlText(title)}</title>`)
box(0,0,W,H,color)
}
function box(x,y,w,h,color,r=0,edge='none',th=1){add(`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${color}" stroke="${edge}" stroke-width="${th}"/>`)}
function dot(x,y,r,color,edge='none',th=1){add(`<circle cx="${x}" cy="${y}" r="${r}" fill="${color}" stroke="${edge}" stroke-width="${th}"/>`)}
function path(d,color=C,th=1,fill='none',cap='round',etc=''){add(`<path d="${d}" fill="${fill}" stroke="${color}" stroke-width="${th}" stroke-linecap="${cap}" stroke-linejoin="round" ${etc}/>`)}
function line(x,y,xx,yy,col=fine,w=1,round=false){path(`M${x} ${y} L${xx} ${yy}`,col,w,'none',round?'round':'butt')}
function xmlText(value){return String(value).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;')}
function txt(x,y,t,size=14,b=1,col=C,align='start',track=0,font=sans){add(`<text x="${x}" y="${y}" font-family="${font}" font-size="${size}" font-weight="${b?700:400}" fill="${col}" text-anchor="${align}" letter-spacing="${track}" style="font-variant-numeric:tabular-nums">${xmlText(t)}</text>`)}
function mid(x,y,t,size,b=1,col=C,track=0){txt(x,y,t,size,b,col,'middle',track)}
function num(x,y,t,size=15,col=C,align='middle'){txt(x,y,t,size,0,col,align,-.35,mono)}
function group(title){add(`<g id="${title}">`)}
function pos(x,y,scale=1){add(`<g transform="translate(${x} ${y}) scale(${scale})">`)}
function end(){add('</g>')}
function chev(x,y,dir='down',a=5,col=C,th=1.8){let b=dir==='left'?-1:1;if(dir==='down')path(`M${x-a} ${y-a*.5}l${a} ${a}l${a} ${-a}`,col,th);else path(`M${x-a*.5*b} ${y-a}l${a*b} ${a}l${-a*b} ${a}`,col,th)}
function plus(x,y,p=true,size=6){line(x-size,y,x+size,y,C,1.8,true);if(p)line(x,y-size,x,y+size,C,1.8,true)}
function arrows(x,y,w){chev(x,y,'left',6);line(x+w/2,y-10,x+w/2,y+10,fine);chev(x+w,y,'right',6)}
function setup(x,y){pos(x,y);for(let i=0;i<3;i++){let yy=(i-1)*7,xx=[4,-4,2][i];line(-10,yy,10,yy,C,1.65,true);dot(xx,yy,2.2,bg,C,1.55)}end()}
function signal(x,y){pos(x,y);for(let i=0;i<4;i++)box(i*4.4,5-3*i,3.2,4+3*i,C,.9);end()}
function wifi(x,y){pos(x,y);path('M-8 -2Q0 -9 8 -2L6.2 0Q0 -5  -6.2 0ZM-5 1.5Q0 -2.7 5 1.5L3.3 3.5Q0 .9 -3.3 3.5ZM-2.2 5Q0 3 2.2 5L0 7.7Z','none',0,C);end()}
function battery(x,y){box(x,y-5.5,23,11,'none',3.2,M,1);box(x+1.6,y-3.9,19.8,7.8,C,1.8);path(`M${x+24.5} ${y-2}q3 2 0 4Z`,'none',0,M)}
function productName(){return typeof appProductName==='string'?appProductName:'Alpha Juno'}
function brand(x,y,h=19){txt(x,y,productName(),h,1,ink,'start',-h*.065)}
function reset(x,y){pos(x,y);path('M-7 -3A8 8 0 1 1 -7.5 3M-7.5 -8.5V-2.5H-1.5',C,1.65);end()}
function slider(x,y,h,v,big=false,max=127,select=false){
let cy=y+h*(big?.5-v/64:1-v/max),hw=big?23:14,hh=big?14:8
let n=big?32:max===3?3:16
for(let i=0;i<=n;i++){
 let yy=y+i*h/n,major=i%4===0||max===3,zero=big&&i===n/2, gap=big?9:6,dist=zero?31:major?(big?20:13):(big?14:8.5)
 for(let side of [-1,1])line(x+side*gap,yy,x+side*dist,yy,zero?ink:major?M:'#999d94',zero?1.5:major?1:.75)
}
line(x,y,x,y+h,big?'#c6c8bf':'#363934',big?6:3.2,true)
if(big){line(x,y,x,y+h,'#454842',3.4,true);if(v)line(x,y+h/2,x,cy,accent,4.5)}
box(x-hw,cy-hh+1.6,2*hw,hh*2,'#c7c8bf',big?3:2)
box(x-hw,cy-hh,2*hw,hh*2,select?accent:ink,big?3:2)
if(big){for(let k of [-9,-6,6,9])line(x-13,cy+k,x+13,cy+k,'#42443f',.8)}
line(x-hw+(big?3:2),cy,x+hw-(big?3:2),cy,big&&v?'#ff6034':paper,big?2.5:1.6)
}
// Schematic units, shared by the envelope plot and its live voice overlay.
function envelopeWidths(){
 return [p[26],p[28],p[30],52,p[32]].map(t=>Math.max(20,t))
}
function graph(x,y,w,h,small=false){
pos(x,y)
const duration = envelopeWidths()
let X=[0];for(let t of duration)X.push(X.at(-1)+t);X=X.map(a=>a/X.at(-1)*w);const Y=[0,p[27],p[29],p[31],p[31],0].map(a=>h*(1-a/127))
for(let i=0;i<=4;i++)line(0,i*h/4,w,i*h/4,i==4?fine:light,.75)
for(let i=0;i<=(small?8:16);i++){let xx=w*i/(small?8:16);line(xx,0,xx,h,light,.65)}
if(!small){
 for(let i=1;i<5;i++)path(`M${X[i]} ${Y[i]}V${h}`,'#898e84',1,'none','butt','stroke-dasharray="3 3"')
 ;['T1','T2','T3','Hold','T4'].forEach((t,i)=>{if(X[i+1]-X[i]>16)mid((X[i]+X[i+1])/2,h+21,t,12,1,M)})
 ;['L1','L2','L3'].forEach((t,i)=>txt(X[i+1]+7,Math.max(5,Y[i+1]-7),t,12,1,C))
}
let d=X.map((xx,i)=>(i?'L':'M')+xx+' '+Y[i]).join(' ')
path(d+'Z','none',0,'#242622','butt','opacity=".055"')
path(d,C,small?1.65:2.2)
const live=typeof followEnvelope==='function' && followEnvelope(x,y,X,Y,small)
for(let i=1;i<5;i++)dot(X[i],Y[i],small?2.95:5.1,i===4||live?bg:accent,i===4||live?C:bg,small?1:1.7)
end()
if(live)drawMonitorOverlay()
if(!small && typeof envelopeHandles==='function')envelopeHandles(x,y,w,h,X,Y,duration)
}
function keys(x,y,w,h,count,phone=false){
pos(x,y);let u=w/count
box(-1,-1,w+2,h+2,C,3)
for(let i=0;i<count;i++){
let xx=i*u,selected=keysDown.has(i*2), cx=xx+u/2
box(xx+.5,0,u-1,h,selected?'#dfdfd6':paper,2)
if(i%7===0)mid(cx,h-12,'C'+(3+octave+i/7),phone?11:12,1,M)
if(selected){box(cx-7,h-20,14,4,accent,1)}
}
for(let i=1;i<count;i++){
 if([3,0].includes(i%7))continue
 let xx=i*u+([-0.0,-.055,.055,0,-.08,0,.08][i%7])*u
 let bw=u*.58,bh=h*.605
 box(xx-bw/2,0,bw,bh,keysDown.has(2*i-1)?accent:ink,2)
 line(xx-bw/2+3,bh-5,xx+bw/2-3,bh-5,'#444641',1)
}
end()
}
const pages=['PLAY','OSC','FILTER','AMP/FX','ENV']
const edges=[245,303,354,421,494,546]
function pageEdges(){
 return typeof standaloneAvailable !== 'undefined' && standaloneAvailable
  ? [245,295,343,397,464,505] : edges
}
// The header has room for about eight characters under Chord.
function chordCaption(notes,limit=8){
 const names=notes.map(note=>note.replace(/-?\d+$/,''))
 for(let shown=names.length;shown>0;shown--){
  const text=names.slice(0,shown).join(' ')+(shown<names.length?' +'+(names.length-shown):'')
  if(text.length<=limit)return text
 }
 return ''
}
function header(i){
start(874,402,3,productName()+' · iPhone 16 Pro · '+pages[i]+' · '+sounds[loaded].code+' '+sounds[loaded].name)
group('ios-landscape')
box(11,138,36,126,'#080907',19)
box(370,389,134,5,C,2.5)
end()
group('preset')
hit(61,0,182,52,'browse',0);num(65,31,sounds[loaded].code,15,M,'start');line(102,15,102,37)
txt(114,33,sounds[loaded].name,nameSize(sounds[loaded].name),1,C,'start',-.7);if(dirty())dot(213,25,2.7,accent)
chev(228,26,'down',5)
end()
group('navigation')
line(65,51,809,51,fine,1)
const nav=pageEdges()
for(let j=0;j<pages.length;j++){
 let x=nav[j],w=nav[j+1]-x
 mid(x+w/2,31,pages[j],12.5,1,i===j?C:M,.25)
 if(i===j)box(x,48,w,3.5,accent)
}
end()

group('keyboard-controls')
const d=nav===edges?0:-39
if(typeof chordAvailable!=='undefined'&&chordAvailable){
 // The app gives 39 px at the right to Settings. The plug-in uses that space.
 const e=d?0:39
 const learning=chordState===3,on=chordState===2
 if(editor&&!expanded){
  txt(682+e,31,'Show keys',12.5,1,C,'end',-.4)
  hit(613+e,0,113,52,'keyboard',0)
 }else{
  plus(518+e,26,false,4);mid(551+e,30.5,'Oct '+(octave>0?'+'+octave:octave),11.5,1,C,-.2);plus(583+e,26,true,4)
  dot(602+e,26,3.2,held?accent:bg,held?accent:M,1.4);txt(610+e,30.5,'Hold',11.5,1,learning?M:C,'start',-.4)
  hit(505+e,0,29,52,'oct',-1);hit(570+e,0,25,52,'oct',1)
  if(!learning)hit(595+e,0,43,52,'hold',0)
  hit(684+e,0,42,52,'keyboard',0)
 }
 const x=(editor&&!expanded?559:658)+e
 const notes=chordNotes.length?', '+chordNotes.join(' '):''
 const status=['empty, tap to learn','off','on','learning, tap to cancel'][chordState]
 add(`<g id="chord" role="button" aria-label="${xmlText('Chord Memory '+status+notes)}">`)
 if(learning)mid(x,30.5,'Learn',11.5,1,accent,-.2)
 else{
  dot(x-16,26,3.2,on?accent:bg,on?accent:M,1.4)
  txt(x-8,30.5,'Chord',11.5,1,C,'start',-.35)
  if(notes)mid(x+1,43,chordCaption(chordNotes),8.5,0,M)
 }
 end()
 hit(x-20,0,42,52,'chord',0)
}else if(editor&&!expanded){
 txt(709+d,31,'Show keys',14,1,C,'end',-.4)
 hit(618+d,0,146,52,'keyboard',0)
}else{
 plus(568+d,26,false,5);mid(604+d,30.5,'Oct '+(octave>0?'+'+octave:octave),12,1,C,-.2);plus(639+d,26,true,5)
 dot(664+d,26,3.6,held?accent:bg,held?accent:M,1.5);txt(674+d,31,'Hold',13.5,1,C,'start',-.45)
 hit(546+d,0,44,52,'oct',-1);hit(617+d,0,44,52,'oct',1)
 hit(661+d,0,52,52,'hold',0);hit(715+d,0,50,52,'keyboard',0)
}
// The plug-in and app offer Compare in the right margin while the sound has edits.
if(typeof compareAvailable==='function'&&compareAvailable()){
 add('<g id="compare" role="button" aria-label="Compare, hold to hear the saved sound">')
 box(815,66,56,30,comparing?accent:'none',4,comparing?accent:M,1)
 mid(843,85,comparing?'Saved':'Compare',10.5,1,comparing?paper:C,-.2)
 end()
 hit(811,54,63,54,'compare',0)
}
line(765+d,15,765+d,37,fine)
pos(738+d,25)
box(-12,-9,24,14,'none',1.3,C,1.45)
for(let j=1;j<=4;j++){let x=j*4.8-12;line(x,-9,x,5,C,1);if(j!=3)box(x-1.8,-9,3.6,8,C,.25)}
path(editor&&!expanded?'M-4 12L0 9L4 12':'M-4 9L0 12L4 9',C,1.5)
end()
hit(766+d,0,d?39:46,52,'expand',0)
pos(789+d,26)
path(expanded?'M-10 -3H-4V-9M4 -9V-3H10M-10 3H-4V9M4 9V3H10':'M-10 -3V-9H-4M4 -9H10V-3M-10 3V9H-4M4 9H10V3',C,1.7)
end()
if(d){
 line(765,15,765,37,fine)
 group('settings')
 pos(789,26)
 const radii=[7.5,10,10,7.5]
 const gear=Array.from({length:32},(_,i)=>{
  const angle=i*Math.PI/16,r=radii[i%4]
  return (i?'L':'M')+(r*Math.cos(angle)).toFixed(2)+' '+(r*Math.sin(angle)).toFixed(2)
 }).join('')
 path(gear+'Z',C,1.45)
 dot(0,0,3.3,'none',C,1.45)
 end();end()
 hit(766,0,46,52,'settings',0)
}
end()
}
function heading(x,title){txt(x,78,title,19,1,C,'start',-.85)}
function mode(r,v){
 txt(r-19,77,v,13,1,M,'end',-.24)
 chev(r-6,72,'down',4,M,1.55)
}
function rule(x){line(x,64,x,208,fine,.85)}
function macro(x,y,label,v,absolute=false){
 const w=349
 txt(x,y,label,14,1,C,'start',-.35)
 num(x+w,y+1,absolute?v:v<0?'−'+(-v):v>0?'+'+v:'0',18,C,'end')
 pos(x+11,y+24)
 const length=w-22
 for(let i=0;i<=48;i++){
 let xx=length*i/48,heavy=i%6===0,zero=!absolute && i===24
 for(let d of [1,-1])line(xx,5.5*d,xx,(zero?16:heavy?11:8.5)*d,zero?C:heavy?M:'#9ca099',zero?1.5:heavy?1:.75)
 }
 line(0,0,length,0,'#cccec5',5.6,true)
 line(0,0,length,0,'#373934',3.2,true)
 let at=length*(absolute?v/127:.5+v/64)
 if(v!==0)line(absolute?0:length/2,0,at,0,absolute?"#696d64":accent,absolute?3.2:4.4)
 box(at-13,-14,26,31,'#c7c8bf',2.8)
 box(at-13,-15.5,26,31,ink,2.8)
 for(let k of [-9,-6,6,9])line(at+k,-9,at+k,9,'#42443f',.8)
 line(at,-13,at,13,!absolute&&v?'#ff6034':paper,2.2)
 end()
}
function response(cutoff=p[16], x=66, y=editor?135:95, w=289, h=editor?202:93){
 group('frequency-response')
 pos(x,y)
 const hz=f=>w*Math.log10(f/20)/3
 for(let i=0;i<5;i++)line(0,h*i/4,w,h*i/4,i===4?fine:light,.75)
 const grid=[20,30,40,50,70,100,200,300,400,500,700,1000,2000,3000,4000,5000,7000,10000,20000]
 for(let v of grid){
 const major=[20,100,1000,5000,20000].includes(v)
 line(hz(v),0,hz(v),h,major?fine:light,major?.8:.5)
 }
 ;[[20,'20 Hz','start'],[100,'100','middle'],[1000,'1k','middle'],[5000,'5k','middle'],[20000,'20k','end']].forEach(([f,l,a])=>txt(hz(f),h+21,l,editor?12:11.5,1,M,a,-.25))
 // Schematic response with a small resonance peak. Frequencies are illustrative.

 const peak=14+259*cutoff/127
 function at(xx){
  let distance=xx-peak
  let highPass=(p[9]-1)*23*Math.pow(Math.max(0,1-xx/90),1.6)
  let rolloff=distance>0?distance*distance/(distance+20):0
  let y=26-p[17]*.19*Math.exp(-Math.pow(distance/19,2))+rolloff+highPass
  return Math.max(1,Math.min(93,y))*h/93
 }
 let py=at(peak), d=''
 for(let xx=0;xx<=289;xx++){d+=(xx?'L':'M')+(xx*w/289)+' '+at(xx).toFixed(2)}
 path(d+'V'+h+'H0Z','none',0,C,'butt','opacity=".055"')
 path('M'+(peak*w/289)+' '+py+'V'+h,'#858981',1,'none','butt','stroke-dasharray="3 3"')
 path(d,C,2.2)
 dot(peak*w/289,py,5.3,accent,bg,1.7)
 if(typeof filterHandle==='function')filterHandle(x+peak*w/289,y+py,w,h)
 end()
 end()
}
function chorusGraphic(left=editor?457:461, top=editor?136:95, w=editor?246:347, h=editor?200:48){
 group('chorus-modulation')
 pos(left,top)
 for(let i=0;i<=16;i++)line(w*i/16,0,w*i/16,h,light,.65)
 for(let i=0;i<=4;i++)line(0,h*i/4,w,h*i/4,i===2?fine:light,.75)
 const f=(x,phase)=>h/2-(h===48?17:h*55/200)*Math.sin(x/w*(1.4+p[34]/25)*Math.PI+phase)
 for(let p of [1.55,0]){
 let d=''
 for(let x=0;x<=w;x+=1)d+=(x?'L':'M')+x+' '+f(x,p).toFixed(2)
 path(d,p?'#969a90':C,p?1.5:1.9)
 }
 const x=w*.625
 path('M'+x+' 0V'+h,'#858981',.9,'none','butt','stroke-dasharray="2 2"')
 dot(x,f(x,1.55),3.8,bg,M,1.25)
 dot(x,f(x,0),4.6,accent,bg,1.25)
 end();end()
}
