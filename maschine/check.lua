-- Host-test double for page navigation, encoder focus and artwork references.
local file=assert(io.open(arg[2]))
local styles=file:read("*a")
file:close()
local focus=0
local shown={}
local function noop() end
local function label()
    return {
        style=function(self,text,style)
            assert(style=="HeadButton" or styles:find("Label."..style.." ",1,true),style)
            self.styleID=style
        end,
        setText=function(_,value) shown[value]=true end,setVisible=noop,setSelected=noop,setEnabled=noop,setNoAlign=noop,
        setPos=function(self,x,y) assert(x>=0 and x<480 and y>=35 and y<272,self.styleID) end
    }
end
package.preload['Scripts/Shared/Helpers/classy']=function() return function() return {} end end
for _,key in ipairs({"Pages/PageMaschine","Components/ScreenMaschine","Helpers/MaschineHelper"}) do
    package.preload["Scripts/Shared/"..key]=noop
end
PageMaschine={__init=function(self,_,ctrl)
    self.Controller=ctrl
    self.ParameterHandler={setParameters=noop}
end,updateParameters=noop,onShow=noop}
function ScreenMaschine()
    return {ScreenLeft={},ScreenRight={},addScreenButtonBar=noop,
        ScreenButton={label(),label(),label(),label(),label(),label(),label(),label()}}
end
local value=0
local text="80"
MaschineHelper={getModulatedValueNormalized=function() return value end,isAutoWriting=noop}
NI={DATA={ParameterCache={
    getFocusPage=function() return focus end,
    advanceFocusPage=function(_,up) focus=focus+(up and 1 or -1) end,
    getParameterByPosition=function(_,n) return n end}},
    GUI={insertLabel=label,ParameterWidgetHelper={getValueString=function() return text end}},
    HW={FEATURE={PADS=true}}}
NHLController={setPadMode=noop,setEncoderMode=noop}
dofile(arg[1])
local p=setmetatable({},{__index=AlphaPanel})
p:__init({updateScreenButtonLEDs=noop,CapacitiveList={assignParametersToCaps=noop}})
p:onShow(true)
for _,n in ipairs({0,1,.2,.4,.5,.6,.8,.33,.67}) do
    value=n
    for page=1,7 do
        p:onScreenButton(page+1,true)
        assert(focus==page-1)
        for i=1,8 do
            p:onCapTouched(i,true)
            if p.focus[page] then assert(p.focus[page]==i) end
            p:onCapTouched(i,false)
        end
        p:refresh(false)
    end
end
-- A factory tone reads A01, an imported one I12-01. The knob row shows only the number.
p:go(1)
for bank,code in pairs({H="H01",I12="I12-01"}) do
    p:draw(1,{0,0,0,0,0,0,0,0},{bank,"01 Rave Siren","Poly","Off","0","0","0","0"})
    assert(shown["Rave Siren"] and shown[code.."    /    Poly"] and shown["Tone 01"])
end
p:go(6)
local turned={}
PageMaschine.onScreenEncoder=function(_,i) turned[i]=true end
for i=1,8 do p:onScreenEncoder(i,1) end
for i=1,8 do assert((turned[i] or false)==(i<=3 or i==5 or i==6)) end
AlphaPanel.matches=function() return true end
value=1
p:refresh(true)
local phase=p.phase
p:onControllerTimer()
assert(math.abs(p.phase-(phase+9.99/50)%1)<.000001)
value=0
p:refresh(true)
phase=p.phase
p:onControllerTimer()
assert(not p.chorusStep and p.phase==phase)
p:go(2)
p:onScreenEncoder(7,1)
p:onScreenEncoder(8,1)
assert(turned[7] and turned[8])
p:onShow(false)
print("Seven panel pages and graph focus passed with mock host")

-- Six voices on Hold, then an early release straight to the T4 boundary.
value=.5
p:go(4)
-- Labels stay outside the marker path, even with adjacent zero times.
for _,v in ipairs({{0,127,0,0,0,127,127,0},{127,0,127,127,127,0,0,0}}) do
    for index=1,8 do
        p.used[1]=0
        p:envelope(v,index)
        for i=1,4 do
            local guide=p.widgets[1][i]
            assert(guide.style=="divider" and guide.y==97)
            assert(guide.x==math.floor(p.segments[i+1].x+.5))
        end
        local labels={}
        for i=1,p.used[1] do
            local item=p.widgets[1][i]
            if item.style=="Stage" or item.style=="StageHot" then
                assert(item.x>=0 and item.x+38<=480)
                labels[item.text]=item
            end
        end
        for i,name in ipairs({"T1","L1","T2","L2","T3","L3","T4","Hold"}) do
            assert(labels[name].style==((i==index and i<8) and "StageHot" or "Stage"))
            assert(labels[name].y==(name:sub(1,1)=="L" and 77 or 175))
        end
        for _,seg in ipairs(p.segments) do assert(seg.dx>=25 and seg.y>=101 and seg.y<=167) end
    end
end
p:refresh(true)
local function packet(voices,levels)
    return "ADC\1\8"..string.rep("\64",16)..voices..levels
end
local zero=string.rep("\0",90)
p:liveGraph(packet(string.rep("\4\128",6),zero))
for i,dot in ipairs(p.dots) do
    assert(dot.visible)
    if i>1 then assert(dot.x>p.dots[i-1].x) end
end
p:liveGraph(packet("\5\0"..string.rep("\0",10),zero))
assert(p.dots[1].x==math.floor(p.segments[5].x+.5)-5 and not p.dots[2].visible)
p:liveGraph(nil)
assert(not p.dots[1].visible)
p:go(3)
local displayed="ADC\1\10"..p.displayKey..string.rep("\0",20)..string.rep("\32",90)
assert(p.displayKey~=p.signature)
p:liveGraph(displayed)
assert(p.bars[1].y==138 and p.bars[1].visible)
local vcf="ADC\1\9"..p.signature..string.rep("\0",20)..string.rep("\42",90)
p:liveGraph(vcf)
assert(p.bars[1].y==128 and p.bars[90].visible)
p:liveGraph(vcf..vcf:sub(6))
assert(not p.bars[1].visible)
p:liveGraph(vcf:sub(1,-2))
assert(not p.bars[1].visible)
for i=1,7 do p:liveGraph(vcf) end
assert(not p.bars[1].visible)
print("FFT, overlapping voices, release, ambiguous and stale frames passed")
