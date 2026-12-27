"""Send a 64-tone bank over the companion protocol and load a tone in the FM-1 simulator."""
import sys
import tempfile
from pathlib import Path

sdk, simulator = map(Path, sys.argv[1:])
sys.path.insert(0, str(sdk / "tools"))
from fm1_companion import Client, ServeLink

# ADB1 with a synthetic 64-tone bank. Patch 1 has cutoff 93.
tone = b"Test Tone\0\0" + bytes(16) + bytes([93]) + bytes(19)
payload = b"ADB1" + b"Test Bank".ljust(25, b"\0") + bytes([64]) + tone * 64
scratch = tempfile.TemporaryDirectory()
link = ServeLink([str(simulator), "--serve", scratch.name])
try:
    client = Client(link)
    assert client.hello()["name"] == "ALPHA DCO"
    banks = client.files()
    assert len(banks) == 4 and all(bank["size"] == 0 for bank in banks)
    client.write(banks[0]["index"], payload)
    assert client.read(banks[0]["index"]) == payload

    def command(line):
        reply = link.cmd(line)
        if not reply[-1].lstrip().startswith("ok"):
            raise AssertionError((line, reply))

    for line in ("expect slot 0", "expect imported -1", "buttons 64", "run 50",
                 "turn 2 1", "run 50", "buttons 0", "run 50", "expect browse 1",
                 "turn 0 2", "run 50", "expect imported -1", "buttons 1024",
                 "run 50", "buttons 0", "run 50", "expect browse 0",
                 "expect imported 2", "expect tone 0", "expect cutoff 93",
                 # Outside the browser, PRESETS stays in the imported bank and wraps.
                 "turn 2 -1", "run 50", "expect imported 2", "expect tone 63",
                 "turn 2 1", "run 50", "expect tone 0"):
        command(line)
    print("  ok 64-tone import and patch load via companion")
finally:
    link.close()
    scratch.cleanup()
