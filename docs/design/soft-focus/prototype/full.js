function titleLine(x,w,title){
 txt(x,90,title,21,1,C,'start',-.85)
 line(x,106,x+w,106,M,1.2)
}
function selectLarge(i,right,w,t){
 txt(right-20,89,t,13.5,1,M,'end',-.32)
 chev(right-6,84,'down',4.4,M,1.5)
 hit(right-w,58,w,48,'open',i)
}
function tallSlider(x,width,i,caption,focus=-1){
 let relative=i<0, val=relative?offsets[-i-1]:p[i],max=relative?32:[7,8,9].includes(i)?3:127,off=[14,15].includes(i)&&!enabled()
 const t=relative?162:161,length=166,at=t+(relative?.5-val/64:1-val/max)*length
 const selected=!relative&&!off&&(active<0?focus:active)===i
 const cap=relative?23:width>=110?22:width>=57?17:15
 const half=relative||width>=110?13:10.5
 if(off)add('<g opacity=".42">')
 let label=caption||labels[i]
 if(label.includes('|')){
  let [a,b]=label.split('|');mid(x,127,a,13.5,1,C,-.35);mid(x,143,b,13.5,1,C,-.35)
 }else mid(x,relative?136:135,label,width>=100?14:12.8,1,C,-.35)
 let n=max===3?3:32
 for(let j=0;j<=n;j++){
 let y=t+length*j/n,zero=relative&&j===n/2,major=n===3||j%4===0
 const d=zero?34:major?(width>=100?21:15):(width>=100?14:10)
 for(let side of [-1,1])line(x+7*side,y,x+side*d,y,zero?C:major?M:'#999e95',zero?1.6:major?1:.75)
 }
 line(x,t,x,t+length,'#c7c9c0',5.6,true);line(x,t,x,t+length,'#363832',3.3,true)
 if(relative&&val!==0)line(x,t+length/2,x,at,accent,4.5)
 box(x-cap,at-half+1.6,cap*2,half*2,'#c8c9bf',2.5)
 box(x-cap,at-half,cap*2,half*2,selected?accent:ink,2.5)
 for(let u of [-6,6])line(x-cap+6,at+u,x+cap-6,at+u,selected?'#fb7549':'#444640',.8)
 line(x-cap+3,at,x+cap-3,at,relative&&val?'#ff6034':paper,relative?2.4:1.9)
 num(x,364,relative&&val>0?'+'+val:String(val).replace('-','−'),width>=100?21:17)
 if(off)end()
 else hit(x-width/2,109,width,265,'slide',i,{top:t,span:length,max,min:relative?-32:0})
}
function tallBank(x,w,ids,names=[],focus=-1){
 let step=w/ids.length
 ids.forEach((id,j)=>tallSlider(x+step*(j+.5),step,id,names[j],focus))
}
function fullEditor(i){
 if(i===0){
 group('tone-modify')
 titleLine(65,419,'Tone Modify')
 if(typeof softFocusGlide==='function' && softFocusGlide(190,84))reset(462,83)
 else {txt(430,88,'0 = preset',13,0,M,'end',-.25);reset(462,83)}
 hit(440,57,44,48,'reset',0)
 tallBank(65,419,[-1,-2,-3,-4],['Brilliance','Envelope|Time','Modulation|Rate','Modulation|Depth'])
 end()
 if(typeof softFocusPlay==='function' && softFocusPlay())return
 group('env-preview');titleLine(508,301,'Envelope')
 path('M785 91L798 78M787 78H798V89',C,1.8)
 graph(509,135,299,202)
 hit(508,57,301,315,'tab',4);end()
 }else if(i===1){
 group('oscillator')
 titleLine(65,580,'Oscillator')
 selectLarge(6,241,92,'Range  '+choices[6][p[6]])
 selectLarge(35,345,100,'Bend  '+p[35]+' st')
 mid(400,89,"PW/PWM",13,1,enabled()?C:M,-.2);selectLarge(0,644,178,'Env  '+shortMode[0][p[0]])
 ;['Pulse','Saw','Sub'].forEach((label,j)=>{
 let y=121+84*j
 box(65,y,127,74,'#e9e8e0',3,'#c5c7bc',.85)
 txt(75,y+22,label,13.5,1,C,'start',-.28)
 num(157,y+22,String(p[j+3]).padStart(2,'0'),13,M,'end');chev(175,y+17,'down',4,M,1.45)
 icon(j+3,p[j+3],77,y+37,102,23,true)
 hit(65,y,127,74,'open',j+3)
 })
 tallBank(201,444,[7,8,14,15,11,12,13],['Sub level','Noise',p[15]?'Depth':'Width','Rate','LFO','Env','Touch'],14)
 for(let x of [328,455])line(x,122,x,365,light,.8)
 end()
 group('lfo');titleLine(665,144,'LFO')
 pos(785,82);path('M-19 0c6 -15 13 -15 19 0s13 15 19 0',C,1.7);end()
 tallBank(665,144,[24,25]);end()
 }else if(i===2){
 group('filter');titleLine(65,744,'Filter')
 selectLarge(1,809,197,'Env  '+shortMode[1][p[1]])
 response();tallBank(372,441,[9,16,17,19,18,20,21],['HPF','Cutoff','Res','Env','LFO','Key','Touch'],16);end()
 }else if(i===3){
 group('amp');titleLine(65,322,'Amplifier')
 selectLarge(2,387,184,'Mode  '+shortMode[2][p[2]])
 tallBank(65,322,[22,23]);end()
 group('chorus');titleLine(419,390,'Chorus')
 txt(754,88,p[10]?'On':'Off',14,1,C,'end',-.25)
 box(766,71,42,24,p[10]?accent:M,12);dot(p[10]?796:778,83,9,paper)
 hit(723,57,88,48,'toggle',10)
 if(!p[10])add('<g opacity=".4">')
 pos(-37,0);chorusGraphic();end()
 tallBank(693,116,[34],['Rate'],34)
 if(!p[10])end()
 end()
 }else{
 group('envelope');titleLine(65,744,'Envelope')
 graph(66,135,290,202)
 tallBank(373,376,[26,27,28,29,30,31,32])
 line(752,123,752,364,fine,.85)
 tallBank(755,54,[33],['Key']);end()
 }
}
function largeChooser(k){
 group('menu-'+k);titleLine(65,744,labels[k])
 let hint={0:'Pitch',1:'Cutoff',2:'Level',3:'03 enables PW/PWM',4:'03 enables PW/PWM',5:'Octaves below the oscillator',6:'Footage',35:'Semitones'}[k]
 txt(750,88,hint,13.5,0,M,'end',-.2)
 path('M782 76L796 90M796 76L782 90',C,1.8)
 hit(765,58,48,46,'close',k)
 let n=choices[k].length,cols=n===4?2:n===6?3:7,gap=10,w=(744-(cols-1)*gap)/cols
 choices[k].forEach((label,j)=>{
 let x=65+j%cols*(w+gap),y=120+127*Math.floor(j/cols),cx=x+w/2,select=j===p[k]
 box(x,y,w,117,select?paper:'#e9e8e0',3,select?C:'#c4c6bc',select?1.2:.85)
 if(select)box(x+1,y+1,w-2,3,accent)
 if(k>=3&&k<=5){
 num(x+15,y+28,String(j).padStart(2,'0'),15,M,'start')
 txt(x+w-16,y+28,label,15,1,C,'end',-.4)
 icon(k,j,x+19,y+50,w-38,44)
 }else if(k<=2){
 pos(x+20,y+38,1.4);modeIcon(k,j,0,0);end()
 let [main,dyn]=label.split(' + ')
 txt(x+178,y+(dyn?54:64),main,16,1,C,'start',-.4)
 if(dyn)txt(x+178,y+76,'+ '+dyn,14,0,M)
 }else{
 num(cx,y+68,label,k===6?36:25,C)
 if(select)dot(cx,y+93,3.5,accent)
 }
 hit(x,y,w,117,'choose',k,{value:j})
 })
 end()
}
