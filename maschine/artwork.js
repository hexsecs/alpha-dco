// Run in the self-contained design study. Keep only fixed artwork in each
// background. Maschine supplies the top 35 pixels and Lua draws the controls.
() => {
  const images = {}
  function asset(key, x, y, width, height, content) {
    images[key] = {width,height,svg:`<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" viewBox="${x} ${y} ${width} ${height}">${defs}${content}</svg>`}
  }
  const controls = {}
  for (let id of new Set(maps.flat())) {
    if (choices[id] || id>=3 && id<=5) {
      controls[id]=max(id)+1
      for(let i=0;i<=max(id);++i) {
        v[id]=i
        asset('control'+id+'v'+i,0,96,116,132,choices[id]?selector(58,id):waveform(58,id))
      }
    }
  }
  v=initial.slice()
  asset('thumb',0,0,44,28,rect(0,0,44,28,'#09090b',3)+rect(1,0,42,24,'url(#cap)',2)+rect(2,11,40,2,white))
  asset('divider',0,0,1,75,rect(0,0,1,75,'#828487'))
  asset('pixel',0,0,4,4,rect(0,0,4,4,amber,2))
  asset('hot',0,0,4,4,rect(0,0,4,4,red,2))
  asset('led',0,0,14,14,dot(7,7,true))
  asset('accent',0,0,118,3,rect(0,0,118,3,red))
  asset('bar',0,0,8,8,rect(0,0,8,8,'#3c260f'))
  // All live elements are supplied by AlphaPanel.lua.
  markers=()=>''
  for(const [name,c] of [['left',amber],['right',red]])
    asset(name,0,0,12,12,'<circle cx="6" cy="6" r="5" fill="'+c+'" stroke="#fff" stroke-width="1.5"/>')
  const oldText=text,oldFader=fader,oldDot=dot
  text=(x,y,...args)=>{
    if(y>=230 || (page===1 && x>200 && y>=90 && y<=184))return ''
    return oldText(x,y,...args)
  }
  selector=waveform=()=>''
  fader=(x,id)=>oldFader(x,id).split('<rect x="'+(x-22)+'"')[0]
  dot=(x,y)=>oldDot(x,y,false)
  graphPanel=side=>{
    let s=''
    if(side) {
      s+=rect(12,76,456,117,'#0f1012',5)+rect(19,83,442,103,'url(#lcd)',3)
      s+=rect(34,116,253,1,'#a27536')+rect(19,83,442,103,'url(#dots)')
    } else {
      s+=rect(12,76,456,117,'#111315',3)
      if(page===3) {
        const X=f=>24+432*Math.log(f/8)/Math.log(33000/8)
        for(let hz of [10,20,50,100,200,500,1000,2000,5000,10000,20000]) {
          s+=rect(X(hz),83,1,88,'#37383b')
          if([20,100,500,2000,10000].includes(hz))s+=text(X(hz),186,hz>=1000?hz/1000+'k':hz,12,gray)
        }
        for(let db of [12,0,-12,-24,-36])s+=rect(24,108-db*1.65,432,1,'#37383b')
      } else {
        for(const x of [24,456])s+=rect(x,101,1,66,'#37383b')
        for(let i=0;i<=4;i++)s+=rect(24,101+16.5*i,433,1,'#37383b')
      }
    }
    for(let i=0;i<4;i++){
      const x=i*120+60
      s+=rect(x-59,201,118,71,'#131417')+rect(x-59,201,118,3,'#454547')
      s+=text(x,224,names[maps[page][side*4+i]].toUpperCase(),14,gray)
    }
    return s
  }
  for(page=1;page<=7;page++){
    for(let side=0;side<2;side++)asset('p'+page+'s'+side,0,35,480,237,screen(side))
  }
  page=3
  asset('axis',0,170,480,102,screen(0))
  asset('spectrum',0,0,3,84,rect(0,0,3,84,'#83afc49c'))
  asset('voice',0,0,10,10,'<circle cx="5" cy="5" r="4.2" fill="'+red+'" stroke="#fff" stroke-width="1.6"/>')
  page=6
  v[10]=0
  asset('p6off',0,35,480,237,screen(1))
  return {images,controls,maps,chorus:Array.from({length:128},(_,n)=>chorusHz(n)),tones:tones.map(t=>t[0]),cutoffs:Array.from({length:128},(_,n)=>{v[16]=n;return cutoffHz()})}
}
