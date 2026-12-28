"""Stage each edition's runtime files for the Linux build.

The file lists and the UTF-8 to GBK script conversion come from the 3DS
packaging tools, so both platforms load the same data.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import build_clzr  # noqa: E402
import stage_romfs  # noqa: E402


def original(dest):
    stage_romfs.stage(dest)
    # There is no 3DS save to import. build_clzr.stage() sets this itself.
    with (dest / "config.lua").open("ab") as config:
        config.write(b"\nCONFIG.SkipLegacyImport = true\n")


def clzr(dest):
    shutil.rmtree(dest, ignore_errors=True)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=dest.parent) as work:
        build_clzr.stage(dest, Path(work))


if __name__ == "__main__":
    editions = {"original": original, "clzr": clzr}
    for name in sys.argv[1:] or editions:
        editions[name](ROOT / "build/linux" / name / "data")
        print(f"Staged build/linux/{name}/data")
