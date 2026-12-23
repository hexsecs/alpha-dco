const original=[0,0,0,3,1,0,1,2,1,1,1,16,10,0,58,43,80,34,24,72,69,12,102,32,47,38,24,113,41,81,52,58,79,57,88,2]
let editor=true
let p=[...original],offsets=[12,-8,0,6],octave=0,keysDown=new Set([6]),held=false,expanded=false,tab=0,menu=-1,hits=[],active=-1
const labels=['Oscillator envelope','Filter envelope','Amplifier mode','Pulse waveform','Saw waveform','Sub waveform','Oscillator range','Sub level','Noise','HPF','Chorus','LFO','Env','Touch','PW/PWM','PWM rate','Cutoff','Res','LFO','Env','Key','Touch','Level','Aftertouch','Rate','Delay','T1','L1','T2','L2','T3','L3','T4','Key','Rate','Bender range']
const choices={
0:['Normal','Inverted','Normal + dynamics','Inverted + dynamics'],
1:['Normal','Inverted','Normal + dynamics','Dynamics only'],
2:['Envelope','Gate','Envelope + dynamics','Gate + dynamics'],
3:['Off','Square','Pulse','PW/PWM'],4:['Off','Saw','Saw 2','PW/PWM','Saw 4','Saw 5'],
5:['−1 oct','−1 oct','−1 oct','−1 oct','−2 oct','−2 oct'],
6:['4′','8′','16′','32′'],35:Array.from({length:13},(_,k)=>String(k))}
const shortMode=[['Normal','Inverted','Normal + dyn','Inv + dyn'],['Normal','Inverted','Normal + dyn','Dyn only'],['Envelope','Gate','Env + dyn','Gate + dyn']]
function enabled(){return p[3]===3||p[4]===3}
function hit(x,y,w,h,action,id,opts={}){hits.push({x,y,w,h,action,id,...opts})}
function icon(kind,id,x,y,w,h,compact=false){
 if(!id&&kind!==5){if(compact)mid(x+w/2,y+h/2+4,'Off',12,1,M);else line(x,y+h/2,x+w,y+h/2,M,1.4);return}
 const a=kind===5&&id>=4?1:kind===4&&id>3?1:2
 const th=compact?1.4:1.85,seg=w/a
 pos(x,y)
 let d=''
 for(let k=0;k<a;k++){
 let u=k*seg
 if(kind===3||kind===5){
 const edges=kind===3?[[0],[.5],[.75],[.63]][id]:[[.5],[.75],[.875],[.5,.625,.875],[.5],[.75]][id]
 d+=(k?'L':'M')+u+' '+h+'V0'
 for(let i=0;i<edges.length;i++)d+='H'+(u+edges[i]*seg)+'V'+(i%2?0:h)
 d+='H'+(u+seg)
 if(kind===3&&id===3)path('M'+(u+seg*.32)+' 0V'+h,M,1,'none','round','stroke-dasharray="2 2"')
 }else{
 d+=(k?'L':'M')+u+' '+h
 if(id===1)d+='L'+(u+seg)+' 0V'+h
 else if(id===2)d+='L'+(u+.5*seg)+' '+h/2+'V'+h+'H'+(u+.75*seg)+'V'+.25*h+'L'+(u+seg)+' 0V'+h
 else if(id===3){
 d+='H'+(u+seg*.37)+'V'+.63*h+'L'+(u+seg)+' 0V'+h
 path('M'+(u+.1*seg)+' '+.9*h+'L'+(u+.37*seg)+' '+.63*h,M,1,'none','round','stroke-dasharray="2 2"')
 }else{
 const n=id===4?4:8
 for(let j=0;j<n;j++){let f=(j+.5)/n
 d+='H'+(u+f*seg)+'V'+(1-f)*h+'L'+(u+(j+1)*seg/n)+' '+(1-(j+1)/n)*h+'V'+h}
 }
 }
 }
 path(d,C,th);end()
}
function modeIcon(k,i,x,y){
 pos(x,y)
 const polarity=i===1&&k<2||k===0&&i===3
 const gate=k===2&&i%2===1, dyn=i>=2
 const curve=(height)=>{let a=polarity?0:28,b=polarity?height:28-height
 if(k===1&&i===3)return 'M0 28H7V'+b+'H85V28H94'
 if(gate)return 'M0 28H8V'+b+'H84V28H94'
 return 'M0 '+a+'L15 '+b+'L33 '+(a+(b-a)*.72)+'L49 '+(a+(b-a)*.45)+'H73L94 '+a}
 if(dyn)path(curve(13),M,1.3,'none','round','stroke-dasharray="3 3"')
 path(curve(28),C,1.9)
 end()
}
function chooser(k){
 group('selector-'+k)
 heading(65,labels[k])
 const extra={3:'03 enables PW/PWM',4:'03 enables PW/PWM',5:'Octaves below the oscillator',6:'Footage',35:'Semitones',0:'Pitch',1:'Cutoff',2:'Level'}
 txt(751,77,extra[k],13,0,M,'end',-.15)
 path('M782 65L796 79M796 65L782 79',C,1.8)
 hit(765,52,48,44,'close',k)
 const n=choices[k].length,gap=n>6?5:9,w=(744-gap*(n-1))/n
 choices[k].forEach((label,i)=>{
 let selected=p[k]===i,x=65+i*(w+gap),cx=x+w/2
 box(x,96,w,110,selected?paper:'#eae9e1',3,selected?C:'#c8cac0',selected?1.25:.8)
 if(selected)box(x+1,96.5,w-2,3,accent,1)
 if(k>=3&&k<=5){
 num(x+11,121,String(i).padStart(2,'0'),13,M,'start')
 txt(x+w-11,121,label,12.5,1,C,'end',-.32)
 icon(k,i,x+15,145,w-30,34)
 }else if(k<=2){
 modeIcon(k,i,cx-47,119)
 mid(cx,184,label,14,1,C,-.35)
 }else{
 num(cx,160,label,n>6?21:29,C)
 if(selected)dot(cx,183,3.5,accent)
 }
 hit(x,96,w,110,'choose',k,{value:i})
 })
 end()
}
function bank(x,w,items,focus=-1){
 const u=w/items.length
 items.forEach((i,j)=>{
 let px=x+(j+.5)*u, max=[7,8,9].includes(i)?3:127, off=(i===14||i===15)&&!enabled()
 if(off)add('<g opacity=".44">')
 mid(px,103,i===14?(p[15]?'Depth':'Width'):i===15?'Rate':labels[i],12.5,1,C,-.35)
 slider(px,122,62,p[i],false,max,!off&&(active<0?focus:active)===i)
 num(px,209,p[i],15)
 if(off)end()
 else hit(x+u*j,96,u,124,'slide',i,{max,top:122,span:62})
 })
}
function selector(id,r,label,width){
 mode(r,label)
 hit(r-width,52,width,44,'open',id)
}
function horiz(x,y,id,str){
 let is=id>=0
 macro(x,y,str,is?p[id]:offsets[-1-id],is)
 hit(x,y-17,349,61,'horizontal',id,{left:x+11,span:327,min:is?0:-32,max:is?127:32})
}
function controls(i){
 if(i===0){
 group('tone-modify')
 heading(65,'Tone Modify')
  if(typeof softFocusGlide==='function')softFocusGlide(260,74)
 txt(757,77,'0 = preset',13,0,M,'end',-.2);reset(789,72)
 hit(767,52,44,44,'reset',0)
 horiz(65,105,-1,'Brilliance');horiz(460,105,-2,'Envelope Time')
 horiz(65,168,-3,'Modulation Rate');horiz(460,168,-4,'Modulation Depth');end()
 }else if(i===1){
 group('oscillator');heading(65,'Oscillator')
 selector(6,233,'Range  '+choices[6][p[6]],85)
 selector(35,332,'Bend  '+p[35]+' st',94)
 selector(0,642,'Env  '+shortMode[0][p[0]],162)
 ;['Pulse','Saw','Sub'].forEach((name,j)=>{
 const cy=106+44*j
 box(65,cy-18,134,36,'#e9e8e0',3,'#c6c8c0',.8)
 txt(75,cy+4.5,name,13,1,C,'start',-.3)
 icon(j+3,p[j+3],121,cy-6,44,12,true)
 chev(185,cy,'down',3.5,M,1.5)
 hit(65,cy-22,134,44,'open',j+3)
 })
 mid(395,77,'PW/PWM',13,1,enabled()?C:M,-.2);for(let edge of [334,457])line(edge,89,edge,210,fine,.8);bank(211,431,[7,8,14,15,11,12,13],14)
 end()
 rule(660);group('lfo');heading(680,'LFO')
 pos(789,71);path('M-19 0c6 -15 13 -15 19 0s13 15 19 0',C,1.7);end()
 bank(674,135,[24,25]);end()
 }else if(i===2){
 group('filter');heading(65,'Filter');selector(1,808,'Env  '+shortMode[1][p[1]],178)
 response();bank(370,442,[9,16,17,19,18,20,21],16);end()
 }else if(i===3){
 group('amplifier');heading(65,'Amplifier');selector(2,414,'Mode  '+shortMode[2][p[2]],171)
 horiz(65,105,22,'Level');horiz(65,168,23,'Aftertouch');end()
 rule(437);group('chorus');heading(460,'Chorus')
 txt(757,77,p[10]?'On':'Off',13,1,C,'end',-.2)
 box(768,60.5,40,23,p[10]?accent:M,12);dot(p[10]?796.5:779.5,72,8.6,paper)
 hit(734,52,76,44,'toggle',10)
 if(!p[10])add('<g opacity=".4">')
 chorusGraphic();horiz(460,168,34,'Rate')
 if(!p[10])end()
 end()
 }else{
 group('envelope');heading(65,'Envelope')
 graph(66,95,289,93);bank(371,386,[26,27,28,29,30,31,32])
 line(760,92,760,208,fine,.8);bank(762,47,[33]);end()
 }
}
function render(){
 hits=[];if(browsing)return browserScreen();header(tab)
 const nav=pageEdges()
 pages.forEach((label,i)=>hit(nav[i],0,nav[i+1]-nav[i],52,'tab',i))

 if(!expanded){
  if(editor){if(menu>=0)largeChooser(menu);else fullEditor(tab)}
  else{if(menu>=0)chooser(menu);else controls(tab)}
 }
 if(!expanded && menu<0 && typeof panelGraphButton==='function')panelGraphButton()
 if(expanded||!editor){group('keyboard-C3-C5');keys(65,expanded?64:224,744,expanded?312:152,15);end()}
 add('</svg>');return s
}
