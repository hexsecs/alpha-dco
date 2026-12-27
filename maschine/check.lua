-- Host-test double for page navigation, encoder focus and artwork references.
local file=assert(io.open(arg[2]))
local styles=file:read("*a")
file:close()
local focus=0
local function noop() end
local function label()
    return {
        style=function(self,text,style)
            assert(style=="HeadButton" or styles:find("Label."..style.." ",1,true),style)
            self.styleID=style
        end,
        setText=noop,setVisible=noop,setSelected=noop,setEnabled=noop,setNoAlign=noop,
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
MaschineHelper={getModulatedValueNormalized=function() return value end,isAutoWriting=noop}
NI={DATA={ParameterCache={
    getFocusPage=function() return focus end,
    advanceFocusPage=function(_,up) focus=focus+(up and 1 or -1) end,
    getParameterByPosition=function(_,n) return n end}},
    GUI={insertLabel=label,ParameterWidgetHelper={getValueString=function() return "80" end}},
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
