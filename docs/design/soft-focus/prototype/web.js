const surface=document.getElementById('surface'),touches=new Map(),search=document.getElementById('search')
function paint(){
 surface.innerHTML=render()
 if(search){
  search.hidden=!browsing||confirmLoad
  if(search.value!==query)search.value=query
 }
}
function focusSearch(){search?.focus()}
function point(e){
 let b=surface.getBoundingClientRect()
 return [(e.clientX-b.left)*874/b.width,(e.clientY-b.top)*402/b.height]
}
function playNote(id,k){
 const prev=touches.get(id)?.key
 if(prev===k)return
 if((browsing||!held)&&prev!==undefined)keysDown.delete(prev)
 if(k!==-1){
  if(!browsing&&held&&keysDown.has(k))keysDown.delete(k)
  else keysDown.add(k)
  if(browsing&&selected>=0){
   const step=k%2?Math.floor(k/2):k/2
   note(selected,48+12*Math.floor(step/7)+[0,2,4,5,7,9,11][step%7]+k%2)
  }
 }
 touches.set(id,{key:k})
 paint()
}
function clearTouches(){touches.clear();if(browsing||!held)keysDown.clear()}
function operate(h){
 if(browsing){clearTouches();browserAct(h)}
 else if(h.action==='browse'){clearTouches();enterBrowser()}
 else {if(['keyboard','expand','tab','open','choose','close'].includes(h.action))clearTouches();act(h)}
 paint()
}
surface.addEventListener('pointerdown',e=>{
 e.preventDefault();surface.setPointerCapture(e.pointerId)
 const [x,y]=point(e),h=findHit(x,y)
 if(h?.action!=='search'&&search)search.blur()
 if(!h){let k=noteAt(x,y);if(k>=0)playNote(e.pointerId,k);return}
 if(browsing&&['pick','star'].includes(h.action)){touches.set(e.pointerId,{row:h,y});return}
 if(h.action==='slide'||h.action==='horizontal'){touches.set(e.pointerId,h);moveFader(h,x,y);paint()}
 else operate(h)
})
surface.addEventListener('pointermove',e=>{
 let t=touches.get(e.pointerId)
 if(!t||t.row)return
 let [x,y]=point(e)
 if('key' in t)playNote(e.pointerId,noteAt(x,y))
 else {moveFader(t,x,y);paint()}
})
function release(e){
 const t=touches.get(e.pointerId);touches.delete(e.pointerId)
 if(t?.row&&e.type==='pointerup'){
 let dy=point(e)[1]-t.y;operate(Math.abs(dy)>23?{action:'page',id:dy<0?1:-1}:t.row)
 }
 if(t&&'key' in t&&(browsing||!held)){keysDown.delete(t.key);paint()}
}
for(let type of ['pointerup','pointercancel','lostpointercapture'])surface.addEventListener(type,release)
let lastWheel=-1000
surface.addEventListener('wheel',e=>{
 if(browsing&&!picker&&!confirmLoad&&Math.abs(e.deltaY)>1){
 e.preventDefault()
 if(e.timeStamp-lastWheel>260){lastWheel=e.timeStamp;operate({action:'page',id:Math.sign(e.deltaY)})}
 }
},{passive:false})
if(search){
 search.addEventListener('input',()=>{stopAll();picker='';query=search.value;fitList();paint()})
 search.addEventListener('keydown',e=>{
 e.stopPropagation()
 if(e.key==='Escape'||e.key==='Enter'){e.preventDefault();search.blur()}
 })
}
window.addEventListener('keydown',e=>{
 if(browsing){
 if(e.key==='Escape')operate({action:'cancel'})
 else if(e.key==='Enter'&&selected!==-1&&!picker)operate({action:confirmLoad?'discard':'load'})
 else if(!picker&&!confirmLoad){
 if(e.key==='ArrowUp'||e.key==='ArrowDown'){e.preventDefault();stopAll();chooseNext(e.key==='ArrowUp'?-1:1);paint()}
 if(e.key===' '){e.preventDefault();if(!e.repeat)operate({action:'preview'})}
 if(e.key==='/'){e.preventDefault();focusSearch()}
 if(e.key.toLowerCase()==='k')operate({action:'showkeys'})
 }
 return
 }
 if(e.key.toLowerCase()==='p')operate({action:'browse'})
 if(e.key.toLowerCase()==='k')operate({action:'keyboard'})
 if(e.key==='Escape'){expanded=false;menu=-1;paint()}
 if(['1','2','3','4','5'].includes(e.key))operate({action:'tab',id:Number(e.key)-1})
})
window.addEventListener('pagehide',stopAll)
keysDown.clear();savedPrefs();paint()
