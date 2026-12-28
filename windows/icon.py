"""Make an edition's .ico file from its artwork."""
from pathlib import Path
import sys

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ART = {"original": "meta/logo.png", "clzr": "mods/clzr/data/dragon.png"}

art = Image.open(ROOT / ART[sys.argv[1]]).convert("RGBA")
art.thumbnail((256, 256))
if max(art.size) < 256:
    scale = 256 // max(art.size)
    art = art.resize((art.width * scale, art.height * scale), Image.Resampling.NEAREST)
canvas = Image.new("RGBA", (256, 256))
canvas.paste(art, ((256 - art.width) // 2, (256 - art.height) // 2), art)
canvas.save(sys.argv[2], sizes=[(16, 16), (32, 32), (48, 48), (256, 256)])
