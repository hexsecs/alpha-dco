"""Stage the fm1-base USB installer beside an existing Alpha DCO web player."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sdk, version, output = sys.argv[1:]
sdk, site = Path(sdk), Path(output)
app = sdk / "alpha-dco"
pkg = Path(f"build-fm1/alpha-dco-{version}.fwsc")
player = site / "emu/index.html"
if not player.is_file():
    sys.exit("Build the browser player first")
(app / "site").mkdir(exist_ok=True)
shutil.copyfile("fm1/README.md", app / "site/landing.md")

# Generate in isolation. make_site replaces its destination and the player
# already has our custom skin. Publish only the synth, never a bootloader update.
with tempfile.TemporaryDirectory() as tmp:
    generated = Path(tmp) / "site"
    subprocess.run([sdk / ".venv/bin/python", sdk / "tools/make_site.py",
                    app, pkg, version, generated], check=True)
    html = (generated / "install/index.html").read_text()
    marker = "const meta = "
    start = html.index(marker) + len(marker)
    meta, length = json.JSONDecoder().raw_decode(html[start:])
    if meta["pkg"] != "../firmware/" + pkg.name:
        sys.exit("Unexpected package path")
    meta["boot"] = None
    html = html[:start] + json.dumps(meta) + html[start + length:]
    html = html.replace("</h1>", """</h1>
<p><strong>Experimental hardware beta.</strong> Recovery from an interrupted update has not
been tested on a physical FM-1. Back up your sounds before continuing. An interrupted update may prevent startup.</p>""", 1)
    (site / "install").mkdir(exist_ok=True)
    (site / "install/index.html").write_text(html)
    firmware = site / "firmware"
    firmware.mkdir(exist_ok=True)
    for src in (generated / "firmware").iterdir():
        if src.name == pkg.name or src.suffix == ".txt":
            shutil.copyfile(src, firmware / src.name)
link = '<a href="../install/">Install on FM-1</a>'
if link not in player.read_text():
    player.write_text(player.read_text().replace("</header>", link + "</header>", 1))
