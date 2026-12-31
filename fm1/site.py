"""Package the fm1-base browser player and apply the RemoteFM1 faceplate."""
import json
from pathlib import Path
import shutil
import sys
from web_audio import configure_audio

sdk, app, site = map(Path, sys.argv[1:])
config = json.loads(Path("RemoteFM1Metadata.json").read_text())
theme = config["skin"]["theme"]
for src in (app / "build/emu", app / "web/words", sdk / "web/fonts"):
    shutil.copytree(src, site / src.name, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("o2", "*.o", "*.map"))
page = site / "emu/index.html"
html = page.read_text().replace("<head>", '<head><link rel="icon" href="../card.png">', 1)
shutil.copyfile("fm1/card.png", site / "card.png")
for color, role in (("#3a3d42", "body"), ("#26282c", "bed"), ("#d9dadc", "key"),
                    ("#c9cacd", "ink"), ("#1f2124", "knob"), ("#2e3135", "key"),
                    ("#e8e8ea", "label"), ("#111214", "bezel")):
    if color not in html:
        raise ValueError("Unexpected fm1-base panel palette")
    html = html.replace(color, theme[role])
html = html.replace("Alpha-DCO", "Alpha DCO").replace(
    'stroke: LABEL, "stroke-width": 3', 'stroke: "' + theme["mark"] + '", "stroke-width": 3')
html = html.replace("text(g, x, y - r - 12, label, 17);",
                    'text(g, x, y - r - 12, label === "ALGORITHM" ? "MACRO" : label, 17);')
html = html.replace("</style>", """
#panel { --panel-lit: #ee4b20; --panel-lit-ink: #171815; --panel-dim: #eeede5;
         --panel-lit-white: #ee4b20; --panel-lit-black: #ee4b20; }
#panel .ctl { touch-action: none; }
header { flex-wrap: wrap; gap: .5rem; }
header a { font-size: 1rem; color: var(--ink); }
.device { filter: drop-shadow(0 6px 10px #22262120); }
</style>""", 1)
html = html.replace("</h1>", """</h1>
<a href="https://github.com/hexsecs/alpha-dco/blob/v0.1.7/fm1/README.md">Controls</a>
<a href="https://github.com/hexsecs/alpha-dco/releases/tag/v0.1.7">RemoteFM1 download</a>
<a href="../presets/">Preset manager</a>
<a href="../cheat/">Cheat sheet</a>""", 1)
page.write_text(configure_audio(html))
(site / ".nojekyll").touch()
shutil.copyfile("fm1/home.html", site / "index.html")
shutil.copytree("fm1/cheat", site / "cheat", dirs_exist_ok=True)
shutil.copyfile("fm1/player-preview.png", site / "player-preview.png")
for image in ("banner.png", "iphone-envelope.png", "iphone-presets.png"):
    shutil.copyfile(Path("docs/readme") / image, site / image)
shutil.copytree("fm1/demos", site / "demos", dirs_exist_ok=True)
for capture in ("maschine-vcf.png", "maschine-env.png"):
    shutil.copyfile(Path("docs/design") / capture, site / capture)
for src in (Path("LICENSE"), sdk / "LICENSE", sdk / "NOTICE", sdk / "CREDITS.md"):
    shutil.copyfile(src, site / (("fm1-base-" if src.parent == sdk else "") + src.name))
