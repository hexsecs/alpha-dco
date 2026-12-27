"""Generate only the large numeric readout, using fm1-base's font renderer."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(sys.argv[1]) / "tools"))
import gen_font

gen_font.SIZES = [("VALUE", "BarlowSemiCondensed-Bold.ttf", 94, 1, False, ord("-"), ord("9"))]
gen_font.main(sys.argv[2])
