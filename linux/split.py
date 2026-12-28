"""Split staged data into what the program ships and what the player supplies.

For each edition this writes <build>/<edition>/code, which goes into the
program. Canglong Zhuri also gets build/assets/canglong-zhuri-assets.zip; the
original edition builds its data from the DOS game instead (src/linux/dos.c).
"""
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile
import os
import shutil

from stage import ROOT
import build_clzr

# Raise together with PACK_MARKER_TEXT in src/linux/assets.c.
FORMAT = 1
CODE = ["config.lua", "hzmb.dat", "script/jymain.lua", "script/editor.lua"]
# Canglong Zhuri has its own versions of these, which belong to its pack.
ORIGINAL_CODE = ["script/jyconst.lua", "script/jymodify.lua",
                 "pic/feedback-bilibili.png", "pic/feedback-xiaohongshu.png"]
ORIGINAL_FOLDERS = ["script/oldevent", "script/newevent"]
# Where the Docker images put the soundfont.
SOUNDFONT = Path(os.environ.get("JY_SOUNDFONT", "/opt/soundfont/TimGM6mb.sf2"))


def copy(source, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)


def original(data, code):
    names = CODE + ORIGINAL_CODE
    for folder in ORIGINAL_FOLDERS:
        names += [p.relative_to(data).as_posix() for p in sorted((data / folder).glob("*.lua"))]
    for name in names:
        copy(data / name, code / name)
    # The asset zip brings SimSun; config.lua prefers it. From a plain DOS folder
    # text uses the game's own font (src/linux/dosfont.c), and this one covers
    # other sizes and characters that font lacks.
    copy(ROOT / "font/bkai00mp.ttf", code / "font/bkai00mp.ttf")
    config = code / "config.lua"
    config.write_bytes(build_clzr.replace_once(
        config.read_bytes().decode("utf-8"),
        'CONFIG.FontName=CONFIG.CurrentPath .."font/simsun.ttf";',
        'CONFIG.FontName=CONFIG.CurrentPath .."font/simsun.ttf";\n'
        'local simsun=io.open(CONFIG.FontName,"rb");\n'
        'if simsun then simsun:close() else CONFIG.FontName=CONFIG.CurrentPath .."font/bkai00mp.ttf" end'
    ).encode("utf-8"))
    copy(ROOT / "linux/dos-recipe.txt", code / "setup/dos-recipe.txt")
    copy(SOUNDFONT, code / "setup/soundfont.sf2")
    copy(SOUNDFONT.parent / "copyright", code / "setup/soundfont-copyright.txt")


def clzr(data, code):
    for name in CODE:
        copy(data / name, code / name)
    assets = ROOT / "build/assets"
    assets.mkdir(parents=True, exist_ok=True)
    pack = assets / "canglong-zhuri-assets.zip"
    with ZipFile(pack, "w", ZIP_DEFLATED) as archive:
        archive.writestr("asset-pack.txt", f"canglong-zhuri {FORMAT}\n")
        for path in sorted(data.rglob("*")):
            relative = path.relative_to(data).as_posix()
            if path.is_file() and relative not in CODE:
                archive.write(path, relative)
    print(f"Wrote {pack.relative_to(ROOT)}")


def main():
    build = ROOT / os.environ.get("JY_BUILD", "build/linux")
    for edition, split in (("original", original), ("clzr", clzr)):
        code = build / edition / "code"
        shutil.rmtree(code, ignore_errors=True)
        split(build / edition / "data", code)


if __name__ == "__main__":
    main()
