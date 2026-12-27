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
// C01-H08 list every value in PG-300 order: envelope modes, oscillator switches,
// oscillator, filter, amplifier, LFO, envelope, then chorus rate and bend range.
const extended=[
 ['Hoover Rise','Lead','A pulsing rave lead that lunges up into each note.',[[1,0,1],[3,3,0,1,3,0,1,1],[0,81,20,100,86],[104,14,0,20,64,20],[71,30],[84,60],[0,127,50,66,38,0,20,0],[106,12]]],
 ['Dust Devil','Lead','A hoover that climbs an octave, then falls away on release.',[[0,0,0],[3,3,0,2,3,0,1,1],[0,81,30,112,90],[92,20,0,26,70,24],[77,30],[86,60],[46,127,0,127,0,127,50,0],[102,12]]],
 ['Rave Siren','Lead','A swirling hoover with a wide, restless pitch wobble.',[[0,0,2],[3,3,2,1,2,0,2,1],[84,0,0,92,80],[108,24,18,14,64,16],[99,20],[80,40],[4,127,40,120,40,116,40,0],[110,12]]],
 ['Vacuum Bass','Bass','A growling hoover bass over a sub two octaves down.',[[1,0,1],[3,3,4,2,3,0,0,1],[0,58,0,108,82],[82,30,0,34,48,20],[53,24],[60,60],[0,127,42,60,30,0,16,0],[98,2]]],
 ['Hoover Choir','Pad','Slow hoover chords with a soft edge and a long tail.',[[0,0,0],[3,3,0,1,2,0,1,1],[10,0,0,96,72],[74,18,8,26,64,20],[81,20],[78,72],[66,127,70,108,60,104,66,0],[98,2]]],
 ['Night Raid','Lead','A hard hoover stab that dives down a fifth to the note.',[[0,0,1],[3,3,3,1,3,0,1,1],[0,58,24,84,94],[98,52,0,40,64,24],[89,30],[86,60],[0,127,40,48,30,0,12,0],[112,12]]],
 ['Barn Stab','Keys','A short warehouse chord stab with a bright snap.',[[0,0,2],[3,3,1,1,2,0,2,1],[0,0,0,70,76],[62,38,0,74,56,0],[119,0],[60,60],[0,127,46,44,34,0,34,30],[94,2]]],
 ['Turbine','Pad','A dark, churning hoover drone that opens slowly.',[[0,0,0],[3,3,5,2,3,1,0,1],[0,0,0,118,68],[46,46,22,58,40,20],[69,20],[52,0],[74,127,84,96,70,100,64,0],[90,2]]],
 ['Dub Plate','Bass','A round, deep sub with almost no edge.',[[0,0,0],[1,0,0,2,3,0,0,0],[0,0,0,0,0],[46,0,0,18,40,0],[81,0],[40,60],[0,127,56,104,56,96,18,0],[60,2]]],
 ['Acid Rain','Bass','A squelching saw line with sharp resonance.',[[0,2,0],[1,1,0,2,1,0,0,0],[0,0,0,0,0],[48,88,0,72,64,30],[127,0],[40,60],[0,127,52,52,40,38,12,0],[60,12]]],
 ['Rubber Stamp','Bass','A springy pulse bass with a quick bounce.',[[0,0,2],[2,0,0,2,2,0,1,0],[0,0,0,0,0],[60,50,0,56,56,0],[127,0],[40,60],[0,127,44,58,38,24,18,20],[60,2]]],
 ['Moped','Bass','A buzzing width-swept bass that never sits still.',[[0,0,0],[3,0,4,2,2,0,1,0],[0,0,0,104,82],[72,26,0,26,56,24],[127,0],[60,60],[2,127,48,100,48,90,16,0],[60,2]]],
 ['Wire Cutter','Bass','A thin, metallic saw with a biting attack.',[[0,0,2],[0,5,1,2,2,0,1,1],[0,0,0,0,0],[68,44,0,54,64,0],[127,0],[40,60],[0,127,40,76,42,56,14,10],[74,2]]],
 ['Slate','Bass','A square bass with a firm, even hold.',[[0,0,1],[1,0,4,2,2,0,1,0],[0,0,0,0,0],[64,16,0,30,52,20],[127,0],[40,60],[0,127,44,70,40,52,14,0],[60,2]]],
 ['Loose String','Bass','A plucked bass with a small pitch slip.',[[2,0,2],[1,1,0,2,1,0,1,1],[0,14,0,0,0],[58,24,0,46,60,0],[101,0],[84,80],[0,127,50,64,54,0,26,24],[66,2]]],
 ['Undertow','Bass','A slow filter swell beneath a wide detuned low end.',[[0,0,0],[3,1,0,2,2,0,0,1],[0,0,0,60,58],[44,32,0,48,44,20],[57,0],[40,60],[52,127,72,84,60,76,38,0],[78,2]]],
 ['Paper Piano','Keys','A light, woody piano with a gentle fade.',[[0,0,2],[2,1,0,1,0,0,1,1],[0,0,0,0,0],[58,8,0,50,72,0],[107,0],[40,60],[0,127,58,78,64,0,36,50],[62,2]]],
 ['Toy Bell','Keys','A small, high chime with a ringing decay.',[[0,0,2],[0,4,0,0,0,0,2,1],[0,0,0,0,0],[70,60,0,34,100,0],[125,0],[40,60],[0,127,56,70,66,0,60,50],[80,2]]],
 ['Clip Clav','Keys','A tight, nasal pluck for fast rhythms.',[[0,0,2],[2,5,0,1,0,0,2,0],[0,0,0,0,0],[74,50,0,48,70,0],[127,0],[40,60],[0,127,42,74,50,0,12,40],[60,2]]],
 ['Blue Harp','Keys','A bright picked string with a shimmering edge.',[[0,0,2],[0,2,0,0,0,0,2,1],[0,0,0,0,0],[82,12,0,38,84,0],[127,0],[40,60],[0,127,52,66,60,0,40,50],[88,2]]],
 ['Organ Loft','Keys','A steady pulse organ with a slow stereo turn.',[[0,3,1],[1,0,1,0,3,0,1,1],[0,0,0,0,0],[84,0,0,10,64,24],[73,24],[86,60],[0,127,0,127,0,127,10,0],[92,2]]],
 ['Vibe Room','Keys','Soft struck bars with a slow filter shimmer.',[[0,0,2],[1,0,0,0,1,0,1,1],[0,0,0,0,0],[56,20,28,36,90,0],[123,0],[84,0],[0,127,60,84,66,0,54,40],[72,2]]],
 ['Music Box','Keys','A tiny, glassy pluck with a clean tail.',[[0,0,2],[1,0,0,0,0,0,2,1],[0,0,0,0,0],[72,76,0,20,110,0],[127,0],[40,60],[0,127,50,60,60,0,54,56],[58,2]]],
 ['Worn Tape','Keys','A mellow electric piano with uneven pitch.',[[0,0,2],[3,0,0,1,1,1,1,1],[18,0,0,50,48],[54,14,0,46,70,0],[123,0],[74,0],[0,127,60,80,68,0,40,30],[70,2]]],
 ['Amber Section','Strings','Warm ensemble strings with an easy attack.',[[0,0,0],[0,3,0,1,1,0,1,1],[10,0,0,70,70],[84,4,0,20,60,24],[113,30],[84,68],[56,127,60,112,56,108,54,0],[92,2]]],
 ['Tall Windows','Strings','High, airy strings with the low end cleared away.',[[0,0,0],[3,3,0,0,0,0,3,1],[10,0,0,64,74],[92,0,0,14,64,20],[79,30],[85,66],[60,127,62,116,56,112,60,0],[94,2]]],
 ['Cellar Bows','Strings','Dark, low strings with a rough bowed edge.',[[0,0,0],[0,2,0,2,2,0,0,1],[8,0,0,0,0],[70,12,0,28,50,24],[77,30],[82,70],[50,127,60,106,58,100,48,0],[86,2]]],
 ['Plucked Row','Strings','A dry, short pizzicato with a wooden body.',[[0,0,2],[0,1,0,1,1,0,1,1],[0,0,0,0,0],[64,16,0,50,64,0],[127,0],[40,60],[0,127,42,48,36,0,32,40],[84,2]]],
 ['Gold Leaf','Brass','A proud, open fanfare with a quick rise.',[[0,0,0],[0,1,0,1,1,0,1,1],[8,0,0,0,0],[54,14,0,66,60,30],[127,30],[85,74],[38,127,54,98,50,92,32,0],[80,2]]],
 ['Felt Horn','Brass','A soft, rounded horn for slow lines.',[[0,0,2],[3,0,0,1,1,0,1,1],[10,0,0,30,0],[50,10,0,40,66,30],[109,30],[84,74],[46,120,56,104,54,98,40,0],[74,2]]],
 ['Short Order','Brass','A clipped section hit with a hard front.',[[0,2,2],[3,1,0,1,2,0,1,1],[0,0,0,60,66],[56,22,0,72,60,20],[101,20],[60,60],[18,127,44,72,38,50,22,0],[90,2]]],
 ['Tin Parade','Brass','A thin, buzzing brass tone with a tight chorus.',[[0,0,0],[2,5,0,1,0,0,2,1],[10,0,0,0,0],[72,34,0,42,64,30],[109,30],[86,72],[34,127,50,100,48,94,28,0],[96,2]]],
 ['Glacier','Pad','A cold, very slow pad that brightens as it holds.',[[0,0,0],[3,3,0,1,1,0,2,1],[6,0,0,84,60],[52,30,12,52,60,20],[83,20],[66,60],[84,127,80,112,70,118,80,0],[82,2]]],
 ['Warm Static','Pad','A hushed chord wrapped in soft noise.',[[0,0,0],[3,0,0,1,1,2,1,1],[6,0,0,70,58],[60,12,0,20,50,20],[95,20],[76,60],[68,127,70,112,60,108,68,0],[74,2]]],
 ['Sea Glass','Pad','A hollow, drifting pulse with a watery sweep.',[[0,0,0],[3,0,1,0,2,0,2,1],[0,0,0,104,66],[66,48,30,22,64,20],[103,20],[60,40],[62,127,66,110,60,106,70,0],[86,2]]],
 ['Nave','Pad','A broad organ-like pad with a deep floor.',[[0,0,0],[1,3,4,1,3,0,0,1],[0,0,0,60,56],[70,6,0,14,50,20],[43,20],[60,60],[64,127,60,120,60,118,74,0],[78,2]]],
 ['Polar Night','Pad','A dark, distant pad with a faint high ring.',[[0,1,0],[3,4,0,1,1,0,1,1],[8,0,0,90,54],[88,66,10,34,56,20],[59,20],[62,60],[76,127,76,110,66,112,78,0],[70,2]]],
 ['Long Exhale','Pad','A bright chord that closes slowly after the attack.',[[0,0,0],[3,1,0,1,1,0,1,1],[6,0,0,66,62],[44,36,0,82,60,20],[83,20],[70,60],[50,127,96,66,80,60,72,0],[84,2]]],
 ['Opal','Pad','A silky, high pad with two slow layers of motion.',[[0,0,0],[3,5,0,0,1,0,3,1],[6,0,0,98,64],[82,18,20,14,70,20],[91,20],[56,30],[66,127,66,114,60,112,74,0],[90,2]]],
 ['Heat Haze','Pad','A blurred, wavering chord with a loose center.',[[0,0,0],[3,3,2,1,1,0,1,1],[24,0,0,80,70],[62,26,20,28,56,20],[83,20],[80,30],[58,127,64,108,60,102,66,0],[104,2]]],
 ['Edge Light','Lead','A cutting saw lead with a steady vibrato.',[[0,0,0],[3,1,0,1,1,0,1,1],[24,0,20,40,60],[88,40,0,28,70,30],[89,30],[87,70],[4,127,50,108,48,104,34,0],[84,2]]],
 ['Tin Whistle','Lead','A pure, breathy whistle with a late vibrato.',[[0,0,0],[1,0,0,0,0,1,2,0],[24,0,20,0,0],[60,34,0,6,120,20],[107,30],[86,74],[34,127,46,112,48,110,34,0],[60,2]]],
 ['Cane Reed','Lead','A narrow reed tone with a woody center.',[[0,0,0],[2,0,2,1,1,0,2,0],[20,0,20,0,0],[78,28,0,16,72,30],[127,30],[85,72],[28,120,46,108,48,106,28,0],[60,2]]],
 ['Ghost Signal','Lead','A hollow metallic lead with a slow width sweep.',[[0,0,0],[3,4,0,1,0,0,2,1],[16,0,20,110,66],[90,54,0,20,80,30],[115,30],[84,60],[8,127,54,106,50,100,46,0],[88,2]]],
 ['Square Dance','Lead','A plain, cheerful square with a quick blip.',[[2,0,1],[1,0,0,1,0,0,1,0],[18,34,20,0,0],[86,12,0,20,64,20],[113,30],[88,68],[0,127,26,0,0,0,10,0],[60,2]]],
 ['Laser Rain','Lead','A falling zap for fills and transitions.',[[0,0,0],[3,1,0,0,0,0,1,1],[0,127,0,60,80],[70,60,0,50,64,0],[109,0],[60,60],[0,127,52,40,48,0,44,30],[98,12]]],
 ['Wind Tunnel','Pad','Filtered noise that rises and falls like weather.',[[0,0,0],[0,0,0,1,0,3,1,1],[0,0,0,0,0],[58,84,44,24,60,20],[127,20],[50,0],[80,127,80,104,70,110,78,0],[72,2]]],
 ['Last Train','Keys','A repeating pulse chord that recedes into the dark.',[[0,0,0],[1,3,0,1,1,0,1,1],[0,0,0,50,54],[56,40,64,34,60,0],[93,0],[88,0],[2,127,66,84,78,0,66,0],[80,2]]]]
const code=i=>'ABCDEFGH'[i>>3]+'0'+(i%8+1)
const sounds=catalog.map(([name,type,desc,attack,cut,res,rate,release,pulse,saw,sub,chorus],i)=>{
 let patch=original.slice()
 if(i){Object.assign(patch,{3:pulse,4:saw,6:type==='Bass'?2:1,7:sub,8:0,10:+!!chorus,14:35+(i*11)%79,15:rate,16:cut,17:res,19:18+(i*13)%60,26:attack,28:30+(i*7)%40,31:type==='Keys'?14:type==='Pad'?82:55,32:release,34:chorus})}
 return {code:code(i),name,type,desc,patch,mods:i?[0,0,0,0]:[12,-8,0,6]}
}).concat(extended.map(([name,type,desc,values],i)=>
 ({code:code(catalog.length+i),name,type,desc,patch:values.flat(),mods:[0,0,0,0]})))
let stars=new Set([0,3,6,9,14]),recent=[0],loaded=0,selected=0,collection=0,kind=0,query='',first=0,browsing=true,browseKeys=false,picker='',confirmLoad=false,playing=-1,soundError=false,homeMode=null
const types=['All types','Pad','Bass','Lead','Keys','Brass','Strings'],groups=['All presets','Favorites','Recent','Factory']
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
 return (g!==1||stars.has(i))&&(!kind||b.type===types[kind])&&[b.name,b.code,b.type].join(' ').toLowerCase().includes(query.trim().toLowerCase())})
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
 let sel=collection===i || (i===4 && collection>i)
 if(sel)box(65,y-10,3.5,20,accent,.8)
 txt(77,y+5,l,i===4?12:14,sel?1:0,sel?C:M,'start',-.28)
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
