const fs=require('fs'),vm=require('vm'),assert=require('assert')
const code=fs.readFileSync('Alpha-Juno-Presets.html','utf8').split('<script>')[1].split('</script>')[0]
const handlers={}
const surface={setPointerCapture(){},addEventListener(type,fn){handlers[type]=fn},getBoundingClientRect(){return {left:0,top:0,width:874,height:402}}}

const searchEvents={}
const input={value:'',addEventListener:(k,f)=>{searchEvents[k]=f},focus(){},blur(){}}
let count=0
class AudioContext{constructor(){this.destination={};this.state='running'}
createBuffer(ch,len,sr){return {getChannelData(){return new Float32Array(len)}}}
createBufferSource(){return {connect(){},start(){count++},stop(){}}}
createGain(){return {gain:{value:1},connect(){}}}}
surface.AudioContext=AudioContext
const context=vm.createContext({document:{getElementById:k=>k==='surface'?surface:input},window:surface})

const run=s=>vm.runInContext(s,context)
run(code)
function event(type,x,y){handlers[type]({type,clientX:x,clientY:y,preventDefault(){},pointerId:1})}
function tap(x,y){event('pointerdown',x,y);event('pointerup',x,y)}
function press(action,id,value){const hit=run("hits").find(h=>h.action===action&&h.id===id&&(value===undefined||h.value===value));assert(hit,JSON.stringify([action,id,value]));tap(hit.x+hit.w/2,hit.y+hit.h/2)}
function check(){if(/NaN|undefined|Infinity/.test(surface.innerHTML)) console.log(run("p"),surface.innerHTML.match(/.{0,60}(NaN|undefined|Infinity).{0,60}/g).slice(0,4));assert(!/NaN|undefined|Infinity/.test(surface.innerHTML));assert(surface.innerHTML.trim().endsWith('</svg>'))}

assert(run('browsing'))
press('preview',0);assert.equal(run('playing'),0);press('preview',0);assert.equal(run('playing'),-1)
press('star',2);assert(run('stars.has(2)'));press('collection',1);press('star',2);assert(!run('stars.has(2)'))
press('collection',0);press('page',1);assert.equal(run('selected'),6);press('page',-1)
input.value='Glass';searchEvents.input();assert.equal(run('selected'),2);press('clear',0)
press('types',0);press('type',2);assert(run('results().every(i=>sounds[i].type==="Bass")'));press('types',0);press('type',0)
press('showkeys',0);assert(run('browseKeys'));tap(76,320);assert.equal(count,2)
press('pick',1);press('preview',0);press('load',0);assert.equal(run('loaded'),1);assert(run('!browsing&&!dirty()&&!editor'));assert(input.hidden)
press('tab',2);tap(462,134);assert(run('dirty()'));let prev=run('p[16]')
tap(125,24);press('pick',0);press('load',0);assert(run('confirmLoad'));press('keep',0);assert.equal(run('p[16]'),prev);assert(run('!browsing&&dirty()&&tab===2'))
tap(125,24);press('pick',0);press('load',0);press('discard',0);assert(run('!dirty()&&loaded===0&&tab===2'))
tap(125,24);input.value='zzz';searchEvents.input();assert.equal(run('selected'),-1);press('all',0);press('cancel',0)
console.log('Browser search, recent changes, favorites, navigation, load and edit protection passed')
for (let isEditor of [true,false]) {run("editor="+isEditor+";expanded=false;menu=-1;p=[...original];paint()")
const seen=new Set()
for(let t=0;t<5;++t){
 press('tab',t)
 assert.equal(run('tab'),t)
 for(const h of [...run('hits')]){
 const id=h.id
 if(['slide','horizontal'].includes(h.action)){
 const vertical=h.action==='slide'
 let x=h.x+h.w/2,y=h.y+h.h/2
 event('pointerdown',x,y);event('pointermove',vertical?x:h.x+2,vertical?h.y+h.h-2:y)
 let getVal=id>=0?'p['+id+']':'offsets['+(-id-1)+']'
 assert.equal(run(getVal),h.min??0)
 check()
 if(id===15)assert(surface.innerHTML.includes('>Width</text>'))
 event('pointermove',vertical?x:h.x+h.w-2,vertical?h.y+2:y)
 assert.equal(run(getVal),h.max);check()
 if(id===15)assert(surface.innerHTML.includes('>Depth</text>'))
 event('pointerup',x,y)
 if(id>=0)seen.add(id)
 }else if(h.action==='open'){
 for(let k=0;k<run("choices["+id+"].length");k++){
 press('open',id)
 assert.equal(run('menu'),id);check()
 press('choose',id,k)
 assert.equal(run('p['+id+']'),k);assert.equal(run('menu'),-1);check()
 }
 seen.add(id)
 }else if(h.action==='toggle'){press('toggle',id);assert.equal(run('p[10]'),0);seen.add(id)}
 run('p=[...original];paint()')
 }
}
assert.equal(seen.size,36)
press('tab',1);press('open',3);press('choose',3,0);assert(!run('enabled()'));assert(!run("hits.some(h=>h.action==='slide'&&h.id===14)"))
press('open',4);press('choose',4,3);assert(run('enabled()'));press('expand',0);assert(run('expanded'));press('expand',0)
}
press('hold',0);tap(85,345);assert(run("keysDown.has(0)"));press('hold',0);assert.equal(run("keysDown.size"),0)
console.log('Tested all 36 parameter IDs, choices, tab transitions, PWM availability, rate behavior, expanded keys and Hold.')
run("editor=true;expanded=false;menu=-1;tab=0;p=[...original];offsets=[12,-8,0,6];paint()")
for(let i=0;i<5;i++){
 press('tab',i)
 const bank=JSON.stringify(run('[p,offsets]'))
 assert(!surface.innerHTML.includes('keyboard-C3-C5'))
 assert(run('noteAt(66,348)')===-1)
 press('keyboard',0);assert(surface.innerHTML.includes('keyboard-C3-C5'));assert.equal(run('tab'),i)
 press('keyboard',0);assert(!surface.innerHTML.includes('keyboard-C3-C5'))
 assert.equal(bank,JSON.stringify(run('[p,offsets]')))
 press('expand',0);assert(run('expanded'));press('expand',0)
 assert(run('editor&&!expanded'));assert.equal(run('tab'),i)
 for(const h of [...run('hits')].filter(a=>a.action==='open')){
 press('open',h.id);press('keyboard',0);assert.equal(run('menu'),h.id)
 press('keyboard',0);press('close',h.id)
 }
}
press('tab',1);press('open',35);press('choose',35,11);press('keyboard',0);press('tab',2);press('keyboard',0)
assert.equal(run('p[35]'),11)
tap(467,230);const cutoff=run('p[16]');assert.notEqual(cutoff,80);press('keyboard',0);assert.equal(run('p[16]'),cutoff)
handlers.keydown({key:'k'});assert(run('editor'))
press('tab',0);tap(640,230);assert.equal(run('tab'),4)
console.log('Visibility, edit persistence, menu continuity, expanded mode, key hit testing, hotkey and graph link passed')
assert.equal(run('sounds.length'),64)
assert.equal(run('new Set(sounds.map(b=>b.name)).size'),64)
assert(run('sounds.every(b=>b.patch.length===36&&b.mods.length===4&&types.includes(b.type))'))
assert.equal(run('sounds.at(-1).code'),'H08')
assert.equal(run('sounds[56].name+sounds[56].code'),'Hoover RiseH01')
const metrics=new Set()
for(let i=0;i<64;i++){
let out=run('clip('+i+')')
assert(out.length===79200&&out.every(Number.isFinite))
let peak=0,rms=0
for(let x of out){peak=Math.max(peak,Math.abs(x));rms+=x*x}
assert(peak<.4&&peak>.15&&Math.sqrt(rms/out.length)>.011)
metrics.add(rms)
}
assert.equal(metrics.size,64)
console.log('All 64 synthesized patches generated unique, non-silent, finite 3.3s buffers')
