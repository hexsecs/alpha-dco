function act(h){
 let i=h.id
 switch(h.action){
 case 'tab':tab=i;menu=-1;expanded=false;active=-1;break
 case 'open':menu=i;break
 case 'close':menu=-1;break
 case 'choose':p[i]=h.value;menu=-1;active=-1;break
 case 'reset':offsets=[0,0,0,0];break
 case 'hold':held=!held;if(!held)keysDown.clear();break
 case 'oct':octave=Math.max(-3,Math.min(3,octave+i));keysDown.clear();break
 case 'toggle':p[i]=1-p[i];break
 case 'keyboard': editor=expanded||!editor;expanded=false;keysDown.clear();held=false;break
 case 'expand':expanded=!expanded;menu=-1;break
 }
}
function moveFader(h,x,y){
 let pos=h.action==='slide'?1-(y-h.top)/h.span:(x-h.left)/h.span
 const low=h.min??0
 let value=Math.round(Math.max(0,Math.min(1,pos))*(h.max-low)+low)
 if(h.id>=0){p[h.id]=value;active=h.id}
 else offsets[-1-h.id]=value
}
function findHit(x,y){return hits.find(h=>x>=h.x&&x<h.x+h.w&&y>=h.y&&y<h.y+h.h)}
function keyAt(x,y,left,top,width,height,count){
 const w=width/count
 if(x<left||x>=left+width||y<top||y>top+height)return -1
 if(y-top<height*.605){
 for(let i=1;i<count;i++){
 if([3,0].includes(i%7))continue
 let step=i+[0,-.055,.055,0,-.08,0,.08][i%7]
 if(Math.abs((x-left)/w-step)<.29)return 2*i-1
 }}
 return 2*Math.floor((x-left)/w)
}
function noteAt(x,y){
 if(browsing&&(!browseKeys||confirmLoad||picker))return -1; if(!browsing&&editor&&!expanded)return -1
 let top=!browsing&&expanded?64:224
 return keyAt(x,y,65,top,744,376-top,15)
}
