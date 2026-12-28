"""Package the bundled Canglong resources with the separately compiled 3DS engine."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
import shutil
import struct

from PIL import Image

if __package__:
    from .package_3ds import extract, package
else:
    from package_3ds import extract, package

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets/canglong-zhuri-assets.zip"
BUILD = ROOT / "build/clzr"
TITLE = "苍龙逐日"


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Unexpected source layout for {old!r}")
    return text.replace(old, new)


def stage(rom):
    """The asset pack is complete apart from the parts shared with the original."""
    if not ASSETS.is_file():
        raise SystemExit(f"Missing asset zip: {ASSETS}")
    with ZipFile(ASSETS) as assets:
        assets.extractall(rom, [name for name in assets.namelist()
                                if not name.startswith("3ds/") and name != "asset-pack.txt"])
    for name in ("jymain.lua", "editor.lua"):
        script = (ROOT / "script" / name).read_bytes().decode("utf-8")
        (rom / "script" / name).write_bytes(script.encode("gbk"))
    config = (ROOT / "config.lua").read_bytes()
    (rom / "config.lua").write_bytes(config + b"\nCONFIG.SkipLegacyImport = true\n")


def home_icon(path, dragon):
    # Keep the platform flags from the original SMDH. Write all 16 language entries.
    icon = bytearray((ROOT / "meta/logo.bin").read_bytes())
    for lang in range(16):
        pos = 8 + lang * 512
        for label, size in ((TITLE, 128), ("金庸群侠传之苍龙逐日", 256), ("SDL / 3DS", 128)):
            icon[pos:pos + size] = label.encode("utf-16le").ljust(size, b"\0")
            pos += size
    pos = 0x2040
    dragon = Image.open(dragon).convert("RGBA")
    for size in (24, 48):
        image = Image.new("RGB", (size, size), (89, 37, 28))
        badge = dragon.resize((size, size), Image.Resampling.NEAREST)
        image.paste(badge, mask=badge.getchannel("A"))
        for y in range(0, size, 8):
            for x in range(0, size, 8):
                for i in range(64):
                    dx = (i & 1) + ((i >> 1) & 2) + ((i >> 2) & 4)
                    dy = ((i >> 1) & 1) + ((i >> 2) & 2) + ((i >> 3) & 4)
                    r, g, b = image.getpixel((x + dx, y + dy))
                    struct.pack_into("<H", icon, pos, (r >> 3) << 11 | (g >> 2) << 5 | b >> 3)
                    pos += 2
    path.write_bytes(icon)


def main():
    BUILD.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=BUILD) as temp:
        work = Path(temp)
        rom = work / "romfs"
        stage(rom)
        home_icon(work / "icon.bin", extract(ASSETS, "3ds/dragon.png", work))
        rsf = (ROOT / "meta/jy.rsf").read_text()
        for old, new in (("Jinyong For 3DS", "Canglong"), ("CTR-P-JYQX", "CTR-P-CLZR"),
                         ("0x1985", "0x1986"), ("build/romfs", str(rom))):
            rsf = replace_once(rsf, old, new)
        package("canglong-zhuri-3ds", BUILD / "engine.elf", rsf, work / "icon.bin",
                extract(ASSETS, "3ds/banner.bin", work))


if __name__ == "__main__":
    main()
