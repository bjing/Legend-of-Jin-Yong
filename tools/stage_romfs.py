"""Stage the original edition's RomFS from the scripts and the asset zip."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import shutil
import struct
import subprocess

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets/jinyong-legend-dos.zip"
SOUNDFONT = Path(os.environ.get("JY_SOUNDFONT", "/opt/soundfont/TimGM6mb.sf2"))


def require(path, what):
    if not path.is_file():
        raise SystemExit(f"Missing {what}: {path}")


def dialogue_index(folder):
    with (folder / "oldtalk.grp").open("rb") as dialogue, (folder / "oldtalk.idx").open("wb") as index:
        offset = 0
        for line in dialogue:
            offset += len(line)
            index.write(struct.pack("<I", offset))


def import_dos(work):
    """Convert the asset zip with the same code the desktop builds use."""
    require(ASSETS, "asset zip")
    require(SOUNDFONT, "soundfont (set JY_SOUNDFONT)")
    tool = ROOT / "build/tools/import_assets"
    tool.parent.mkdir(parents=True, exist_ok=True)
    flags = subprocess.run(["pkg-config", "--cflags", "sdl", "lua5.1"], check=True,
                           capture_output=True, text=True).stdout.split()
    sources = ["tools/import_assets.c", "src/linux/dos.c", "src/linux/xmi.c", "src/charset.c"]
    # --gc-sections drops the drawing code in charset.c, and with it SDL itself.
    subprocess.run(["gcc", "-O2", "-std=gnu11", "-ffunction-sections", "-Wl,--gc-sections",
                    "-Isrc", *flags, *sources, "-o", tool, "-lminizip", "-lz", "-lm"],
                   cwd=ROOT, check=True)
    code = work / "code"
    (code / "setup").mkdir(parents=True)
    shutil.copyfile(ROOT / "hzmb.dat", code / "hzmb.dat")
    shutil.copyfile(ROOT / "linux/dos-recipe.txt", code / "setup/dos-recipe.txt")
    shutil.copyfile(SOUNDFONT, code / "setup/soundfont.sf2")
    data = work / "data"
    data.mkdir()
    subprocess.run([tool, ASSETS, data, code], check=True)
    require(data / "font/simsun.ttf", "simsun.ttf in the asset zip")
    return data


def stage(dest):
    shutil.rmtree(dest, ignore_errors=True)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=dest.parent) as temp:
        shutil.copytree(import_dos(Path(temp)), dest)
    # The importer writes BMP under these names; store real, smaller PNG files.
    for name in ("title", "dead", "end"):
        path = dest / "pic" / f"{name}.png"
        with Image.open(path) as image:
            picture = image.convert("RGB")
        picture.save(path, "PNG")
    for name in ("config.lua", "hzmb.dat", "pic/feedback-bilibili.png",
                 "pic/feedback-xiaohongshu.png"):
        shutil.copyfile(ROOT / name, dest / name)
    scripts = [ROOT / "script" / name for name in
               ("jyconst.lua", "jymain.lua", "editor.lua", "jymodify.lua")]
    for folder in ("oldevent", "newevent"):
        scripts.extend(sorted((ROOT / "script" / folder).glob("*.lua")))
    for source in scripts:
        target = dest / source.relative_to(ROOT)
        target.parent.mkdir(parents=True, exist_ok=True)
        # Game text and Lua string keys use GBK in the 3DS runtime.
        target.write_bytes(source.read_bytes().decode("utf-8").encode("gbk"))


if __name__ == "__main__":
    stage(ROOT / "build/romfs")
