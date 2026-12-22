const catalog=[
 ['Soft Focus','Pad','A slow swell with a soft pulse and a wide chorus.',24,80,34,43,79,3,1,2,88],
 ['Sub Transit','Bass','A low square wave with a quick, rounded attack.',2,44,48,0,25,1,0,3,0],
 ['Glass Reed','Lead','A narrow pulse with a bright edge and light vibrato.',5,102,24,28,36,3,0,1,31],
 ['Quiet Wire','Keys','A plucked attack that settles into a soft chord.',1,87,18,0,53,2,1,0,52],
 ['Silk Brass','Brass','A bright saw with a gentle rise and a short tail.',14,95,19,12,35,1,2,1,68],
 ['Daybreak','Strings','A long attack and layered saws with a wide stereo tail.',48,94,12,32,86,0,3,1,96],
 ['Jetty','Bass','A dry bass with a resonant bite and fast decay.',1,62,76,0,12,2,1,3,0],
 ['Halation','Pad','Soft movement above a low, sustained note.',39,62,22,20,103,3,4,2,79],
 ['Night Bus','Keys','A short bell tone with a warm, hollow body.',2,73,51,0,39,1,0,0,49],
 ['Air Choir','Pad','A slow, airy chord with a shifting pulse.',56,90,43,24,107,3,2,0,70],
 ['Brass Line','Brass','A tight brass stab with a bright, brassy tail.',8,113,29,0,20,2,1,2,37],
 ['Split Pea','Bass','A pinched pulse doubled by a deep sub.',2,51,42,20,15,3,0,3,0],
 ['Rosewood','Keys','A soft-edged pluck with a dark decay.',3,61,29,0,28,2,2,1,18],
 ['Slow Bow','Strings','A gradual swell and a long, smooth release.',64,79,8,12,90,0,3,1,83],
 ['Pilot','Lead','A clean, bright lead with a pulsing top note.',4,96,49,52,32,3,1,0,0],
 ['Linen','Pad','A hazy, low chord with muted upper harmonics.',34,49,7,0,96,1,2,2,40]]
const sounds=catalog.map(([name,type,desc,attack,cut,res,rate,release,pulse,saw,sub,chorus],i)=>{
 let patch=original.slice()
 if(i){Object.assign(patch,{3:pulse,4:saw,6:type==='Bass'?2:1,7:sub,8:0,10:+!!chorus,14:35+(i*11)%79,15:rate,16:cut,17:res,19:18+(i*13)%60,26:attack,28:30+(i*7)%40,31:type==='Keys'?14:type==='Pad'?82:55,32:release,34:chorus})}
 return {code:(i<8?'A':'B')+'0'+(i%8+1),name,type,desc,patch,mods:i?[0,0,0,0]:[12,-8,0,6]}
})
let stars=new Set([0,3,6,9,14]),recent=[0],loaded=0,selected=0,collection=0,kind=0,query='',first=0,browsing=true,browseKeys=false,picker='',confirmLoad=false,playing=-1,soundError=false,homeMode=null
const types=['All types','Pad','Bass','Lead','Keys','Brass','Strings'],groups=['All presets','Favorites','Recent','Bank A','Bank B']
function nameSize(t){return Math.min(19,177/t.length)}
function dirty(){return p.some((v,i)=>v!==sounds[loaded].patch[i])||offsets.some((v,i)=>v!==sounds[loaded].mods[i])}
function savedPrefs(){
 try{let d=JSON.parse(localStorage.getItem('aj-preset-browser-v1'))
 if(d&&Array.isArray(d.stars)&&Array.isArray(d.recent)){stars=new Set(d.stars.filter(i=>sounds[i]));recent=[0,...d.recent.filter(i=>i!==0&&sounds[i])]}}catch{}
}
function savePrefs(){try{localStorage.setItem('aj-preset-browser-v1',JSON.stringify({stars:[...stars],recent}))}catch{}}
const perPage=()=>browseKeys?3:6
function results(g=collection){
 return (g===2?recent:sounds.map((_,i)=>i)).filter(i=>{let b=sounds[i]
 return (g!==1||stars.has(i))&&(g<3||b.code[0]===(g===3?'A':'B'))&&(!kind||b.type===types[kind])&&[b.name,b.code,b.type].join(' ').toLowerCase().includes(query.trim().toLowerCase())})
}
function fitList(prefer=selected){
 const ids=results()
 selected=ids.includes(prefer)?prefer:ids[0]??-1
 first=selected<0?0:Math.floor(ids.indexOf(selected)/perPage())*perPage()
}
function enterBrowser(){
 homeMode={editor,expanded,tab,menu}
 browseKeys=!editor||expanded
 browsing=true;picker='';query='';kind=0;collection=0;fitList(loaded)
}
function leaveBrowser(commit){
 if(commit&&selected<0)return
 if(commit&&loaded!==selected&&dirty()&&!confirmLoad){confirmLoad=true;return}
 if(commit&&loaded!==selected){
 loaded=selected;p=sounds[loaded].patch.slice();offsets=sounds[loaded].mods.slice();active=-1
 recent=[loaded,...recent.filter(n=>n!==loaded)];savePrefs()
 }
 confirmLoad=false;picker='';browsing=false
 if(homeMode){editor=homeMode.editor;expanded=homeMode.expanded;tab=homeMode.tab;menu=commit?-1:homeMode.menu}
 else {editor=!browseKeys;expanded=false;tab=0;menu=-1}
 keysDown.clear()
}
function chooseNext(step){
 let a=results()
 if(!a.length)return
 fitList(a[Math.max(0,Math.min(a.length-1,a.indexOf(selected)+step))])
}
function star(x,y,on,r=8){
 let points=Array.from({length:10},(_,j)=>[x+(j%2?.45:1)*r*Math.sin(Math.PI*j/5),y-(j%2?.45:1)*r*Math.cos(Math.PI*j/5)])
 path(points.map(([a,b],i)=>(i?'L':'M')+a+' '+b).join(' ')+'Z',on?C:'#767972',1.35,on?C:'none')
}
function keyboardBadge(x,y,up){
 pos(x,y)
 box(-12,-9,24,14,'none',1.3,C,1.45)
 for(let j=1;j<=4;j++){let xx=j*4.8-12;line(xx,-9,xx,5,C,1);if(j!==3)box(xx-1.8,-9,3.6,8,C,.25)}
 path(up?'M-4 12L0 9L4 12':'M-4 9L0 12L4 9',C,1.5);end()
}
function caps(x,y,t){txt(x,y,t,10.6,1,M,'start',1.1)}
function bsHeader(){
 start(874,402,3,productName()+' · Presets')
 box(11,138,36,126,'#080907',19);box(370,389,134,5,C,2.5)
 txt(65,35,'Presets',23,1,C,'start',-1.1)
 box(224,11,200,34,'#e7e6de',4)
 dot(241,26,5.5,'none',M,1.6);line(245,30,249,34,M,1.7,true)
 if(typeof document==='undefined'&&!query)txt(259,33,'Search presets',14,0,M,'start',-.3)
 else if(query){if(typeof document==='undefined')txt(259,33,query.slice(0,17),14,0,C,'start',-.3);path('M400 24L408 32M408 24L400 32',M,1.6);hit(386,2,40,52,'clear',0)}
 hit(222,2,query?164:204,52,'search',0)
 txt(448,33,types[kind],14,1,kind?C:M,'start',-.35);chev(529,28,'down',4.5,M,1.6)
 hit(431,2,117,52,'types',0)
 txt(710,33,browseKeys?'Hide keys':'Show keys',14,1,C,'end',-.4)
 keyboardBadge(738,27,!browseKeys);hit(618,1,144,54,'showkeys',0)
 line(765,16,765,39,fine)
 path('M782 20L796 34M796 20L782 34',C,1.85);hit(766,1,46,54,'cancel',0)
 line(65,56,809,56,fine)
}
function filters(){
 const compact=browseKeys
 const scrollable=typeof wideList!=='undefined'&&wideList
 if(compact&&scrollable){
  const title=collectionBank()?.name||groups[collection]
  txt(65,137,title.length>18?title.slice(0,17)+'…':title,13,1,M)
  return
 }
 if(!compact){
  const bankHeader=scrollable?234:264
  caps(65,84,'LIBRARY');line(65,96,201,96,M,1)
  caps(65,bankHeader,'BANKS');line(65,bankHeader+12,201,bankHeader+12,M,1)
 }
 const spacing=scrollable?38:45
 const libraryTop=compact?93:scrollable?117:119, bankTop=scrollable?270:299
 groups.forEach((l,i)=>{
 if(compact&&i>2)return
 let y=i>2?bankTop+(i-3)*spacing:libraryTop+i*spacing
 let sel=collection===i || (i===5 && collection>i)
 if(sel)box(65,y-10,3.5,20,accent,.8)
 txt(77,y+5,l,i===5?12:14,sel?1:0,sel?C:M,'start',-.28)
 num(197,y+5,results(i).length,13,M,'end')
 const height=spacing-1
 hit(65,y-(scrollable?height/2:22),136,height,'collection',i)
 })
}
function list(){
 const scrollable = typeof wideList !== 'undefined' && wideList
 let ids=results(),N=perPage(),top=browseKeys?77:96
 if(!browseKeys){
 const title = typeof collectionTitle === 'function' ? collectionTitle().toUpperCase() : 'SOUNDS'
 caps(224,84,title.length > 19 ? title.slice(0,18)+'…' : title)
 if(scrollable)num(529,84,ids.length,12.5,M,'end')
 else{
 num(427,84,ids.length?(first+1)+'–'+Math.min(first+N,ids.length)+' / '+ids.length:'0 / 0',12.5,M,'end')
 chev(464,79,'left',4.5,first?C:fine);chev(507,79,'right',4.5,first+N<ids.length?C:fine)
 hit(442,56,43,40,'page',-1);hit(485,56,43,40,'page',1)
 }
 line(224,96,529,96,M)
 }else{top=71}
 if(scrollable)return
 for(let k=0;k<N;k++){
 let i=ids[first+k]
 if(i===undefined)break
 let y=top+k*45,b=sounds[i],sel=selected===i
 if(sel){box(224,y+1,305,44,'#e2e2d9');box(224,y+1,3.5,44,accent)}
 num(238,y+28,b.code,13.5,sel?C:M,'start')
 txt(283,y+28,b.name,15,sel?1:0,C,'start',-.32)
 txt(479,y+27,b.type,12.5,0,M,'end',-.12)
 star(507,y+22.8,stars.has(i),8.5)
 line(224,y+45,529,y+45,light,.8)
 hit(224,y,261,45,'pick',i);hit(485,y,44,45,'star',i)
 }
 if(!ids.length){mid(376,browseKeys?118:198,'No matching presets',15,1,C,-.4);mid(376,browseKeys?155:236,'Clear filters',14,1,M);hit(310,browseKeys?128:208,132,44,'all',0)}
 if(browseKeys&&ids.length>N){
 let h=N*45
 box(536,top,2.8,h,light,1.4)
 box(536,top+h*first/ids.length,2.8,Math.min(N,ids.length-first)*h/ids.length,M,1.4)
 }
}
function button(x,y,w,label,dark,action,triangle=false){
 box(x,y,w,44,dark?C:bg,3,dark?C:'#92958d',1)
 let color=dark?paper:C,xx=x+w/2
 if(triangle){
 if(playing===selected)box(xx-31,y+17,10,10,accent,1)
 else path('M'+(xx-38)+' '+(y+16)+'l10 6l-10 6Z','none',0,color)
 }
 mid(xx+(triangle?9:0),y+27,label,14,1,color,-.35);hit(x,y,w,44,action,0)
}
function details(){
 if(selected<0)return
 let b=sounds[selected],c=browseKeys,now=selected===loaded
 let y=c?79:84
 caps(555,y,b.code+'   /   '+b.type.toUpperCase())
 if(now){
 dot(732,y-4,3.3,accent);txt(743,y,dirty()?'Edited':'Current',12.5,1,M,'start',-.2)
 }
 txt(554,c?110:126,b.name,c?23:27,1,C,'start',c?-1:-1.3)
 if(!c){
 trace(556,150,251,81,selected)
 let lines=['']
 for(let word of b.desc.split(' ')){
 if((lines.at(-1)+' '+word).length>34)lines.push(word)
 else lines[lines.length-1]=(lines.at(-1)+' '+word).trim()
 }
 lines.forEach((t,i)=>txt(555,263+20*i,t,13.5,0,M,'start',-.14))
 }else{
 if(!(typeof wideList !== 'undefined' && wideList) && results().length>3){
 chev(568,135,'left',4,first?C:fine)
 mid(626,139,(first+1)+'–'+Math.min(first+3,results().length)+' of '+results().length,12.5,0,M)
 chev(685,135,'right',4,first+3<results().length?C:fine)
 hit(548,112,44,44,'page',-1);hit(662,112,44,44,'page',1)
 }
 }
 if(soundError)txt(c?808:555,c?139:306,'No audio',12,1,M,c?'end':'start')
 if(!(typeof wideList!=='undefined'&&wideList))button(555,c?163:321,121,playing===selected?'Stop':'Preview',false,'preview',true)
 if(typeof collectionTitle !== 'function')button(686,c?163:321,123,now?'Done':'Load',true,'load')
}
function typeList(){
 txt(65,92,'Sound type',20,1,C,'start',-.7)
 types.forEach((t,i)=>{
 let x=65+i*107
 box(x,112,101,68,i===kind?paper:'#e8e7df',3,i===kind?C:fine,.95)
 if(i===kind)box(x+1,112,99,3,accent)
 mid(x+50.5,151,t,14,1,C,-.25);hit(x,112,101,68,'type',i)
 })
}
function browserScreen(){
 bsHeader()
 if(confirmLoad&&!(typeof dialog!=='undefined'&&dialog)){
 hits=hits.filter(h=>h.action==='cancel')
 let y=browseKeys?0:60
 txt(65,94+y,'Replace your edits?',21,1,C,'start',-.9)
 txt(65,124+y,'Loading '+sounds[selected].name+' will discard unsaved changes to '+sounds[loaded].name+'.',15,0,M)
 button(65,y+151,140,'Keep editing',false,'keep');button(217,y+151,157,'Discard and load',true,'discard')
 }else if(picker==='type')typeList()
 else{filters();list();details()}
 if(browseKeys){group('keyboard-C3-C5');keys(65,224,744,152,15);end()}
 add('</svg>');return s
}
