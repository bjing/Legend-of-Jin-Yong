"""Stage what the Linux and Windows builds ship next to the engine.

For each edition this writes <build>/<edition>/code: the scripts and a few free
files. The builds carry no game art, sound, maps or dialogue; the player
supplies those on first run (src/linux/assets.c).
"""
from pathlib import Path
import os
import shutil
import sys

ROOT = Path(__file__).resolve().parents[1]
CODE = ["script/jymain.lua", "script/editor.lua"]
# Canglong Zhuri has its own versions of these, which come in its asset pack.
ORIGINAL_CODE = ["script/jyconst.lua", "script/jymodify.lua"]
ORIGINAL_FOLDERS = ["script/oldevent", "script/newevent"]
# Where the Docker images put the soundfont.
SOUNDFONT = Path(os.environ.get("JY_SOUNDFONT", "/opt/soundfont/TimGM6mb.sf2"))


def copy(source, target):
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(source, target)


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Unexpected source layout for {old!r}")
    return text.replace(old, new)


def script(name, code):
    # Game text and Lua string keys use GBK in the runtime.
    target = code / name
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes((ROOT / name).read_bytes().decode("utf-8").encode("gbk"))


def config(code, edition):
    text = (ROOT / "config.lua").read_bytes().decode("utf-8")
    # The engine runs from inside the data directory, not from a RomFS mount.
    text = replace_once(text, 'CONFIG.CurrentPath ="romfs:/"', 'CONFIG.CurrentPath =""')
    if edition == "original":
        # The asset zip brings SimSun. From a plain DOS copy Traditional text uses
        # the game's own font (src/linux/dosfont.c), and bkai00mp covers what that
        # lacks. bkai00mp is missing many Simplified characters, so those use Unifont.
        font = 'CONFIG.FontName=CONFIG.CurrentPath .."font/simsun.ttf";'
        text = replace_once(text, font, font + '\n'
                            'local simsun=io.open(CONFIG.FontName,"rb");\n'
                            'if simsun then simsun:close() '
                            'else CONFIG.FontName=CONFIG.CurrentPath .."font/bkai00mp.ttf"; '
                            'CONFIG.SimplifiedFontName=CONFIG.CurrentPath .."font/unifont.otf" end')
    # There is no 3DS save to import.
    text += "\nCONFIG.SkipLegacyImport = true\n"
    (code / "config.lua").write_bytes(text.encode("utf-8"))


def stage(build, edition):
    code = build / edition / "code"
    shutil.rmtree(code, ignore_errors=True)
    # Earlier builds staged complete data here, which the engine would prefer.
    shutil.rmtree(build / edition / "data", ignore_errors=True)
    code.mkdir(parents=True)
    config(code, edition)
    copy(ROOT / "hzmb.dat", code / "hzmb.dat")
    for name in CODE:
        script(name, code)
    if edition != "original":
        return
    for name in ORIGINAL_CODE:
        script(name, code)
    for folder in ORIGINAL_FOLDERS:
        for path in sorted((ROOT / folder).glob("*.lua")):
            script(path.relative_to(ROOT).as_posix(), code)
    for name in ("bkai00mp.ttf", "unifont.otf", "unifont-LICENSE.txt"):
        copy(ROOT / "font" / name, code / "font" / name)
    copy(ROOT / "linux/dos-recipe.txt", code / "setup/dos-recipe.txt")
    copy(SOUNDFONT, code / "setup/soundfont.sf2")
    copy(SOUNDFONT.parent / "copyright", code / "setup/soundfont-copyright.txt")


if __name__ == "__main__":
    out = ROOT / os.environ.get("JY_BUILD", "build/linux")
    for edition in sys.argv[1:] or ("original", "clzr"):
        stage(out, edition)
        print(f"Staged {out / edition / 'code'}")
