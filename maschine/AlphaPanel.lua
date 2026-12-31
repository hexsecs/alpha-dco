-- Data tables are prepended by artwork.py. The host owns encoder movement.
-- Page lifecycle adapted from the MIT inMusic panel example (see Panel-LICENSE.txt).
require "Scripts/Shared/Pages/PageMaschine"
require "Scripts/Shared/Components/ScreenMaschine"
require "Scripts/Shared/Helpers/MaschineHelper"
local class = require 'Scripts/Shared/Helpers/classy'
AlphaPanel = class('AlphaPanel', PageMaschine)
local cache = NI.DATA.ParameterCache
local tabs = {"BACK","PLAY","DCO","VCF","ENV","LFO","VCA/FX","VOICE"}
local params = {
    [3]={"HIGH PASS","CUTOFF","RESONANCE","LFO DEPTH","ENV MODE","ENV DEPTH","KEY FOLLOW","AFTERTOUCH"},
    [4]={"ATTACK TIME","PEAK LEVEL","TIME 2","LEVEL 2","TIME 3","SUSTAIN LEVEL","RELEASE TIME","KEY FOLLOW"}
}
local function round(n) return math.floor(n+.5) end
local function current() return cache.getFocusPage(App)+1 end

function AlphaPanel.matches()
    if not AlphaPanel.PageID or not MaschineHelper:isShowingPlugins() then return false end
    local slot=NI.DATA.StateHelper.getFocusSlot(App)
    local module=slot and slot:getModule()
    local info=module and module:getInfo()
    return info and info:getId()==NI.DATA.ModuleInfo.ID_PLUGINHOST
        and NI.DATA.SlotAlgorithms.getDisplayName(slot)=="Alpha DCO"
end

function AlphaPanel:__init(controller)
    PageMaschine.__init(self,"AlphaPanel",controller)
    self.PageLEDs={NI.HW.LED_CONTROL}
    self.Screen=ScreenMaschine(self)
    self.sides={self.Screen.ScreenLeft,self.Screen.ScreenRight}
    self.Screen:addScreenButtonBar(self.sides[1],{"BACK","PLAY","DCO","VCF"},"HeadButton")
    self.Screen:addScreenButtonBar(self.sides[2],{"ENV","LFO","VCA/FX","VOICE"},"HeadButton")
    self.ParameterHandler.PrevNextPageFunc=function(inc)
        if pages[current()+inc] then cache.advanceFocusPage(App,inc>0) end
    end
    self.focus={[3]=2,[4]=7}
    self.widgets={{},{}}
    self.tick=0
    self.phase=.25
end

-- Reuse labels across redraws. Skip image, position and text changes if identical.
function AlphaPanel:put(side,style,x,y,text)
    local i=self.used[side]+1
    self.used[side]=i
    local item=self.widgets[side][i]
    if not item then
        item={label=NI.GUI.insertLabel(self.sides[side],"Alpha"..side.."x"..i)}
        self.widgets[side][i]=item
    end
    local label=item.label
    if item.style~=style then
        label:style("","Alpha"..style)
        label:setNoAlign(true)
        item.style,item.text,item.x=style,nil,nil
        item.visible=false
    end
    if not item.visible then label:setVisible(true) item.visible=true end
    x,y=round(x),round(y)
    if item.x~=x or item.y~=y then label:setPos(x,y) item.x,item.y=x,y end
    if text and text~=item.text then label:setText(text) item.text=text end
end

-- The plug-in publishes only reduced display data in RAM. Match the current
-- page's eight knob values. Never mix traces from indistinguishable instances.
local function readLive()
    if not io or not io.open then return end
    local file=io.open("/dev/shm/alpha-dco-live-v1","rb")
    if not file then return end
    local packet=file:read(5+118*64+1)
    file:close()
    return packet
end
function AlphaPanel:liveFrame(packet)
    if not packet or #packet>5+118*64 or (#packet-5)%118~=0
        or packet:sub(1,4)~="ADC\1" then return end
    local seq=packet:byte(5)
    if seq~=self.sequence then self.sequence=seq self.age=0
    else self.age=self.age+1 end
    if self.age>=6 then return end
    local offset=self.pg==3 and 0 or 8
    local found
    for start=6,#packet,118 do
        local key=packet:sub(start+offset,start+offset+7)
        if key==self.signature or key==self.displayKey then
            if found then return end
            found=packet:sub(start+16,start+117)
        end
    end
    return found
end

-- A label can be reused for other controls when switching pages. Keep its
-- cached geometry and visibility in sync with the live position.
local function move(item,x,y)
    local visible=x~=nil
    if item.visible~=visible then
        item.label:setVisible(visible)
        item.visible=visible
    end
    if not visible then return end
    x,y=round(x),round(y)
    if item.x~=x or item.y~=y then
        item.label:setPos(x,y)
        item.x,item.y=x,y
    end
end
function AlphaPanel:liveGraph(packet)
    local data=self:liveFrame(packet)
    if self.pg==3 then
        for i,item in ipairs(self.bars) do
            local height=data and math.min(84,data:byte(12+i)) or 0
            move(item,height>0 and (72+(i-1)*4) or nil,170-height)
        end
    elseif self.pg==4 then
        for i,item in ipairs(self.dots) do
            local stage=data and data:byte(2*i-1) or 0
            local seg=self.segments[stage]
            if seg then
                local progress=data:byte(2*i)
                local count,rank=0,0
                for j=1,6 do
                    if data:byte(2*j-1)==stage and math.abs(data:byte(2*j)-progress)<=2 then
                        count=count+1
                        if j<i then rank=rank+1 end
                    end
                end
                -- Spread simultaneous voices along the line, including Hold.
                local t=progress/255
                if count>1 then
                    local spacing=math.min(8/math.sqrt(seg.dx^2+seg.dy^2),1/(count-1))
                    local span=spacing*(count-1)
                    t=math.max(0,math.min(1-span,t-span/2))+rank*spacing
                end
                move(item,seg.x+t*seg.dx-5,seg.y+t*seg.dy-5)
            else move(item) end
        end
    end
end

function AlphaPanel:envelope(v,index)
    self.segments={}
    local times={v[1]+4,v[3]+4,v[5]+4,56,v[7]+4}
    local levels={v[2],v[4],v[6],v[6],0}
    local total=0
    for _,t in ipairs(times) do total=total+t end
    -- Reserve space for short stages without changing ordinary time ratios.
    local minimum=total*.085
    total=0
    for i,t in ipairs(times) do
        times[i]=math.max(minimum,t)
        total=total+times[i]
    end
    local labels={"T1","T2","T3","Hold","T4"}
    local x,y=24,167
    for i,t in ipairs(times) do
        local dx,dy=432*t/total,167-levels[i]*66/127-y
        self.segments[i]={x=x,y=y,dx=dx,dy=dy}
        x,y=x+dx,y+dy
        if i<5 then self:put(1,"divider",x,97) end
    end
    -- Draw the contour and markers on top of the moving stage boundaries.
    for i,seg in ipairs(self.segments) do
        local x,y,dx,dy=seg.x,seg.y,seg.dx,seg.dy
        local count=math.ceil(math.max(dx,math.abs(dy))/3)
        local hot=(i<4 and index==2*i-1) or (i==5 and index==7)
        for j=0,count-1 do
            self:put(1,hot and "hot" or "pixel",x+dx*j/count-2,y+dy*j/count-2)
        end
        self:put(1,hot and "StageHot" or "Stage",x+dx/2-19,175,labels[i])
        x,y=x+dx,y+dy
        if i<4 then
            local selected=index==2*i
            self:put(1,selected and "StageHot" or "Stage",x-19,77,"L"..i)
            if selected then self:put(1,"led",x-7,y-7) end
        end
    end
end

-- Base frequency response using the same two Q curves as core/SignalPath.h.
local function interpolate(n,values)
    local steps={0,32,64,96,112,127}
    for i=2,#steps do
        if n<=steps[i] then
            local p=(n-steps[i-1])/(steps[i]-steps[i-1])
            return values[i-1]*(values[i]/values[i-1])^p
        end
    end
end
function AlphaPanel:filter(v,index)
    local fc=cutoff[v[2]+1]*(1-.007*v[3]/127)
    local a=interpolate(v[3],{.5411961,1.233,1.982,3.269,4.198,5.001})
    local b=interpolate(v[3],{1.306563,1.341,1.996,3.304,4.307,4.918})
    local gain=interpolate(v[3],{1,.688,.472,.242,.153,.157})
    local mark=fc
    if index==1 then mark=({340,0,200,800})[v[1]+1] end
    local function y(hz)
        local r,t=hz/fc,hz/340
        local hp=1
        if v[1]==0 then hp=math.sqrt(((2-t*t)^2+(2.36*t)^2)/((1-t*t)^2+(1.68*t)^2))
        elseif v[1]>1 then hp=hz/math.sqrt(hz^2+(v[1]==2 and 200 or 800)^2) end
        local d=(1-r*r)^2
        local db=20*math.log(hp*gain/math.sqrt((d+(r/a)^2)*(d+(r/b)^2)))/math.log(10)
        return math.max(83,108-db*1.65)
    end
    for i=0,144 do
        local py=y(8*(33000/8)^(i/144))
        if py<=170 then self:put(1,"pixel",22+i*3,py-2) end
    end
    if mark>0 then
        local x=24+432*math.log(mark/8)/math.log(33000/8)
        self:put(1,"led",x-7,math.min(170,y(mark))-7)
    end
end

-- The controller ticks at 50 Hz. Use the DSP delay laws, with a local phase
-- because Maschine exposes control values, not the audio thread's oscillator.
function AlphaPanel:moveChorus()
    local m=.5+.5*math.sin(2*math.pi*self.phase)
    local x=round(24+432*self.phase)-6
    self.leftDot:setPos(x,round(180-16*(.6+5.6*m*math.sqrt(m))))
    self.rightDot:setPos(x,round(180-16*(.6+3.2*(1-m))))
end

function AlphaPanel:draw(pg,values,strings)
    self.used={0,0}
    self:put(1,"p"..pg.."s0",0,35)
    local bypass=pg==6 and values[5]<.5
    self:put(2,bypass and "p6off" or "p"..pg.."s1",0,35)
    self.chorusStep=nil
    local index=self.focus[pg]
    if pg==1 then
        -- The tone's text is its number and name, "01 Soft Focus". Imported banks are I1 to I32.
        local slot=round(values[2]*7)
        local number,name=strings[2]:sub(1,2),strings[2]:sub(4)
        local gap=#strings[1]>1 and "-" or ""
        self:put(1,"Title",215,94,name)
        self:put(1,"Detail",215,139,strings[1]..gap..number.."    /    "..strings[3])
        self:put(1,"led",45+57*slot,205)
    elseif pg==6 then
        local hz=chorusHz[round(values[6]*127)+1]
        self:put(2,"Value",1,235,strings[5])
        self:put(2,"Value",121,235,strings[6])
        self:put(2,"Value",301,235,string.format("%.3f Hz",hz))
        if not bypass then
            self.chorusStep=hz/50
            self:put(2,"left",18,90)
            self.leftDot=self.widgets[2][self.used[2]].label
            self:put(2,"right",18,90)
            self.rightDot=self.widgets[2][self.used[2]].label
            self:moveChorus()
        end
    elseif index then
        local v={}
        for i=1,8 do
            local limit=(pg==3 and (i==1 or i==5)) and 3 or 127
            v[i]=round(values[i]*limit)
        end
        self.signature=string.char(v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8])
        -- Maschine may retain a previous preset's normalized values in its
        -- parameter cache. Keep a second key from the VST display strings.
        local shown={}
        local modes={Normal=0,Inverse=1,["Dyn +"]=2,["Dyn only"]=3}
        for i=1,8 do
            local limit=(pg==3 and (i==1 or i==5)) and 3 or 127
            local n=tonumber(strings[i])
            if pg==3 and i==5 then n=modes[strings[i]] end
            shown[i]=n and n>=0 and n<=limit and n%1==0 and n or v[i]
        end
        self.displayKey=string.char(shown[1],shown[2],shown[3],shown[4],shown[5],shown[6],shown[7],shown[8])
        v=shown
        if pg==3 then
            self.bars={}
            for i=1,90 do
                self:put(1,"spectrum",72+(i-1)*4,170)
                self.bars[i]=self.widgets[1][self.used[1]]
            end
            -- Crop the sliding bars at the baseline before drawing the curve.
            self:put(1,"axis",0,170)
            self:filter(v,index)
        else
            self:envelope(v,index)
            self.dots={}
            for i=1,6 do
                self:put(1,"voice",24,184)
                self.dots[i]=self.widgets[1][self.used[1]]
            end
        end
        local detail=pg==3 and "VCF" or "ENVELOPE"
        if pg==3 and index==2 then
            local hz=cutoff[v[2]+1]
            detail=hz>=1000 and string.format("%.2f kHz",hz/1000) or string.format("%.0f Hz",hz)
        elseif pg==3 and index==1 then detail=({"BOOST","FLAT","200 Hz","800 Hz"})[v[1]+1]
        elseif pg==3 and index==5 then detail=strings[index] end
        self:put(2,"Detail",32,84,detail)
        self:put(2,"Param",30,118,params[pg][index])
        self:put(2,"Big",300,85,tostring(v[index]))
        local limit=(pg==3 and (index==1 or index==5)) and 3 or 127
        for i=1,round(40*v[index]/limit) do self:put(2,"bar",34+(i-1)*10.35,164) end
    end
    for i,id in ipairs(pages[pg]) do
        if pg==6 and i>3 then break end
        local side,x=i<=4 and 1 or 2,60+120*((i-1)%4)
        local text=strings[i]
        if index then
            if index==i then self:put(side,"accent",x-59,201) end
        elseif pg==1 and i<=4 then
            text=({"Bank ","Tone ","","Chord "})[i]..(i==2 and text:sub(1,2) or text)
        elseif frames[id] then
            self:put(side,"control"..id.."v"..round(values[i]*(frames[id]-1)),x-58,96)
        else
            self:put(side,"thumb",x-22,198-98*values[i])
        end
        self:put(side,index and #text<=4 and "Number" or "Value",x-59,index and 228 or 235,text)
    end
    for side=1,2 do
        for i=self.used[side]+1,#self.widgets[side] do
            local item=self.widgets[side][i]
            if item.visible then item.label:setVisible(false) item.visible=false end
        end
    end
end

function AlphaPanel:updateScreenButtons()
    for i,name in ipairs(tabs) do
        local b=self.Screen.ScreenButton[i]
        b:style(name,"HeadButton")
        b:setVisible(true)
        b:setEnabled(true)
        b:setSelected(i==current()+1)
    end
    self.Controller:updateScreenButtonLEDs(self.Screen.ScreenButton)
end

function AlphaPanel:refresh(force)
    local pg=current()
    if not pages[pg] then return end
    local values,strings,parameters={},{},{}
    local changed=force or self.pg~=pg
    for i=1,8 do
        local p=cache.getParameterByPosition(App,i-1)
        if not p then return end
        if pages[pg][i]>=0 then parameters[i]=p end
        values[i]=math.min(1,math.max(0,MaschineHelper.getModulatedValueNormalized(p) or 0))
        strings[i]=NI.GUI.ParameterWidgetHelper.getValueString(p,MaschineHelper.isAutoWriting()) or ""
        if self.last and (self.last[i]~=values[i] or self.lastText[i]~=strings[i]) then
            if self.pg==pg and self.focus[pg] and not self.touch then self.focus[pg]=i end
            changed=true
        end
    end
    if force or self.pg~=pg then
        -- Bypass automatic host bindings for this page so legacy VST slots
        -- 4, 7 and 8 cannot edit filter aftertouch or PWM behind the graph.
        NHLController:setEncoderMode(pg==6 and NI.HW.ENC_MODE_NONE or NI.HW.ENC_MODE_CONTROL)
        self.ParameterHandler.NumPages=7
        self.ParameterHandler.PageIndex=pg
        self.ParameterHandler:setParameters(parameters,true)
        self.Controller.CapacitiveList:assignParametersToCaps(self.focus[pg] and {} or parameters)
        self:updateScreenButtons()
    end
    if changed then self:draw(pg,values,strings) end
    self.pg,self.last,self.lastText=pg,values,strings
    if pg==3 or pg==4 then self:liveGraph(readLive()) end
end
function AlphaPanel:updateParameters(force)
    self:refresh(true)
    PageMaschine.updateParameters(self,force)
end
function AlphaPanel:onShow(show)
    if show then
        if not pages[current()] then self:go(1) end
        if NI.HW.FEATURE.PADS then NHLController:setPadMode(NI.HW.PAD_MODE_SOUND) end
        self:refresh(true)
    else
        self.touch=nil
        NHLController:setEncoderMode(NI.HW.ENC_MODE_NONE)
    end
    PageMaschine.onShow(self,show)
end
function AlphaPanel:onScreenEncoder(i,inc)
    if current()==6 then
        if not pages[6][i] or pages[6][i]<0 then return end
    end
    return PageMaschine.onScreenEncoder(self,i,inc)
end
function AlphaPanel:onCapTouched(i,down)
    if current()==6 and pages[6][i]==-1 then return end
    if self.focus[current()] and i>=1 and i<=8 then
        if down then self.touch=i self.focus[current()]=i self:refresh(true)
        elseif self.touch==i then self.touch=nil end
    elseif PageMaschine.onCapTouched then PageMaschine.onCapTouched(self,i,down) end
end
function AlphaPanel:go(target)
    local n=current()
    for i=1,math.abs(target-n) do cache.advanceFocusPage(App,target>n) end
    self.touch=nil
    self:refresh(true)
end
function AlphaPanel:onScreenButton(i,pressed)
    if not pressed then return end
    if i==1 then NHLController:getPageStack():popPage()
    elseif pages[i-1] then self:go(i-1) end
end
function AlphaPanel:onControllerTimer()
    self.tick=self.tick+1
    if self.chorusStep and self.pg==6 then
        self.phase=(self.phase+self.chorusStep)%1
        self:moveChorus()
    end
    if self.tick%2~=0 then return end
    if not AlphaPanel.matches() then
        local stack=NHLController:getPageStack()
        if stack:getTopPage()==AlphaPanel.PageID then stack:popPage() end
    else self:refresh(false) end
end
