"""Stage each edition's runtime files for the Linux build.

The file lists and the UTF-8 to GBK script conversion come from the 3DS
packaging tools, so both platforms load the same data.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import shutil
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import build_clzr  # noqa: E402
import stage_romfs  # noqa: E402


def use_relative_paths(dest):
    # The engine runs from inside the data directory, not from a RomFS mount.
    config = dest / "config.lua"
    text = config.read_bytes().decode("utf-8")
    text = build_clzr.replace_once(text, 'CONFIG.CurrentPath ="romfs:/"',
                                   'CONFIG.CurrentPath =""')
    config.write_bytes(text.encode("utf-8"))


def original(dest):
    stage_romfs.stage(dest)
    # There is no 3DS save to import. build_clzr.stage() sets this itself.
    with (dest / "config.lua").open("ab") as config:
        config.write(b"\nCONFIG.SkipLegacyImport = true\n")
    use_relative_paths(dest)


def clzr(dest):
    shutil.rmtree(dest, ignore_errors=True)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=dest.parent) as work:
        build_clzr.stage(dest, Path(work))
    use_relative_paths(dest)


if __name__ == "__main__":
    editions = {"original": original, "clzr": clzr}
    out = ROOT / os.environ.get("JY_BUILD", "build/linux")
    for name in sys.argv[1:] or editions:
        editions[name](out / name / "data")
        print(f"Staged {out / name / 'data'}")
