"""Generate Alpha DCO Custom Resources from the HTML panel study."""
import json
import os
import sys
from pathlib import Path

from playwright.sync_api import sync_playwright

here = Path(__file__).resolve().parent
root = Path(sys.argv[1])
pictures = root / 'pictures/Maschine/HW/MH1071/AlphaDCO'
styles = root / 'stylesheets/Maschine/HW/MaschineMH1071'
scripts = root / 'Scripts/Maschine/MaschineMH1071/Pages'
for folder in (pictures, styles, scripts):
    folder.mkdir(parents=True, exist_ok=True)

html = (here.parent / 'docs/design/maschine-plus.html').read_text()
with sync_playwright() as pw:
    browser = pw.chromium.launch(channel=os.getenv('CHROME_CHANNEL'))
    tab = browser.new_page()
    tab.set_content(html.replace('const text=', 'let text=').replace('const dot=', 'let dot='))
    data = tab.evaluate((here / 'artwork.js').read_text())
    tab.set_content('<style>*{margin:0}svg{display:block}</style><main></main>')
    rules = []
    for name, image in data['images'].items():
        tab.locator('main').evaluate('(el,s)=>el.innerHTML=s', image['svg'])
        tab.locator('svg').screenshot(path=pictures / (name+'.png'), omit_background=True)
        rules.append(f'Label.Alpha{name} {{ width: {image["width"]}; height: {image["height"]}; '
                     f'image: url("Maschine/HW/MH1071/AlphaDCO/{name}.png"); }}')
    browser.close()

for style, width, height, font in [('Value', 118, 36, 20), ('Number', 118, 40, 28),
                                  ('Title', 245, 41, 22), ('Detail', 245, 32, 16),
                                  ('Stage', 38, 17, 13), ('StageHot', 38, 17, 13),
                                  ('Big', 148, 76, 60), ('Param', 256, 40, 21)]:
    color = '255,207,120' if style in ('Number','Value') else '60,38,15'
    color = {'Stage': '198,198,198', 'StageHot': '255,112,78'}.get(style, color)
    rules.append(f'''Label.Alpha{style} {{
    width: {width}; height: {height};
    font-name: $fontPragmatica; font-size: {font};
    foreground-color: rgb({color});
    horizontal-alignment: center; vertical-alignment: center;
}}''')
(styles / 'AlphaPanel.txt').write_text('\n'.join(rules)+'\n')


def lua_array(items):
    return json.dumps(items).replace('[', '{').replace(']', '}')


config = ('local pages = '+lua_array(data['maps'][1:])+'\n'
          'local tones = '+lua_array(data['tones'])+'\n'
          'local chorusHz = '+lua_array(data['chorus'])+'\n'
          'local cutoff = '+lua_array(data['cutoffs'])+'\n'
          'local frames = {'+', '.join(f'[{k}]={v}' for k,v in data['controls'].items())+'}\n')
(scripts / 'AlphaPanel.lua').write_text(config+(here / 'AlphaPanel.lua').read_text())
