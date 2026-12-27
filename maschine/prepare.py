#!/usr/bin/env python3
"""Build a private overlay from a local 3.7.3 export. Never edit the card."""
import argparse
from pathlib import Path
import shutil

controller = 'Scripts/Maschine/MaschineMH1071/MaschineControllerMH1071.lua'
control = 'Scripts/Maschine/MaschineMK3/Pages/ControlPageMK3.lua'
skin = 'stylesheets/Maschine/HW/MaschineMH1071/MaschineMH1071Styles.txt'
register = 'self.PageManager:register(NI.HW.PAGE_POWER, MaschineMH1071.."PowerPage", "PowerPage", true)'
button = 'function ControlPageMK3:setupScreenButton4()'
power = '@import url("Maschine/HW/MaschineMH1071/PowerPage.txt");'

# Integration based on inMusic's MIT example. See Panel-LICENSE.txt.
hook = '''
    if NI.HW.PAGE_ID then
        local ok,err=pcall(function()
            self.PageManager:register(NI.HW.PAGE_ID, MaschineMH1071.."AlphaPanel", "AlphaPanel", true)
            AlphaPanel.PageID=NI.HW.PAGE_ID
        end)
        if not ok then
            print("Alpha DCO panel unavailable: "..tostring(err))
            self.PageManager.Pages[NI.HW.PAGE_ID]=nil
        end
    end
'''
buttons = '''
local function alphaSelected()
    local panel=rawget(_G,"AlphaPanel")
    if not panel then return false end
    local ok,active=pcall(panel.matches)
    return ok and active
end

function ControlPageMK3:onScreenButtonDefault(index)
    if index==4 and not self.Controller:getShiftPressed() and alphaSelected() then
        self:hidePresets()
        NHLController:getPageStack():pushPage(AlphaPanel.PageID)
        return
    end
    ControlPageStudio.onScreenButtonDefault(self,index)
end

function ControlPageMK3:setupScreenButton4()
    if not self.Controller:getShiftPressed() and alphaSelected() then
        local b=self.Screen.ScreenButton[4]
        b:style("PANEL","HeadButton")
        b:setVisible(true)
        b:setEnabled(true)
        b:setSelected(false)
        return
    end
'''


def prepare(source, output, assets):
    if output.exists() or source.resolve() in output.resolve().parents:
        raise ValueError('Choose a new output directory outside the export.')
    if source.name != '3.7.3':
        raise ValueError('Expected the Built-in/3.7.3 directory.')
    files = {name: (source / name).read_text(encoding='utf8') for name in (controller, control, skin)}
    if 'function ControlPageMK3:onScreenButtonDefault' in files[control]:
        raise ValueError('This export already has a custom button handler.')
    free = next((key for key in ('PAGE_DEMO', 'PAGE_TAP_TEMPO', 'PAGE_ARPEGGIATOR')
                 if 'NI.HW.'+key not in files[controller]), None)
    if not free:
        raise ValueError('No unused panel page ID.')
    for path, anchor, replacement in (
        (controller, register, register+hook.replace('PAGE_ID', free)),
        (control, button, buttons),
        (skin, power, power+'\n@import url("Maschine/HW/MaschineMH1071/AlphaPanel.txt");'),
    ):
        if files[path].count(anchor) != 1 or 'AlphaPanel' in files[path]:
            raise ValueError('Unrecognized or modified resource '+path)
        files[path] = files[path].replace(anchor, replacement)
    dest = output / 'Native Instruments/Maschine Resources/Custom/3.7.3'
    shutil.copytree(assets, dest)
    for name, text in files.items():
        (dest / name).parent.mkdir(parents=True, exist_ok=True)
        (dest / name).write_text(text, encoding='utf8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('export', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    prepare(args.export, args.output, Path(__file__).resolve().parent / 'Panel')
    print('Private overlay prepared in', args.output)
