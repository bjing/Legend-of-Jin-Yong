"""Write build/assets/jinyong-legend-dos.zip, the original edition's asset file.

    python3 tools/make_asset_zip.py path/to/dos/game

It holds the DOS game files that setup reads (src/linux/dos.c), and two things
the DOS game does not have: the ending song (sound/game25.wav) and the SimSun
font (font/simsun.ttf). Put it next to the program, or choose it on first run.
"""
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile
import sys

ROOT = Path(__file__).resolve().parents[1]
# Read by dos.c itself; the recipe names the rest.
ALWAYS = {"talk.grp", "talk.idx", "title.big", "dead.big", "mmap.col", "endcol.col",
          "kend.grp"} | {f"game{song:02}.xmi" for song in range(1, 25)}


def needed():
    names = set(ALWAYS)
    for line in (ROOT / "linux/dos-recipe.txt").read_text(encoding="ascii").splitlines():
        kind, *rest = line.split()
        if kind == "F":
            names.add(rest[1])
        elif kind in ("r", "p"):
            name = rest[0]
            # A picture file and its index: x.grp and x.idx, or smpNNN and sdxNNN.
            index = name[:-4] + ".idx" if name.endswith(".grp") else name[0] + "dx" + name[3:]
            names |= {name, index}
    return sorted(names)


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    files = {p.name.lower(): p for p in Path(sys.argv[1]).iterdir() if p.is_file()}
    names = needed()
    missing = [name for name in names if name not in files]
    if missing:
        raise SystemExit(f"Not in the game folder: {', '.join(missing)}")
    out = ROOT / "build/assets/jinyong-legend-dos.zip"
    out.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(out, "w", ZIP_DEFLATED) as archive:
        for name in names:
            if name == "mmap.idx":
                # The CD release pads this file; keep the index at its end.
                archive.writestr(name, files[name].read_bytes()[-34924:])
            else:
                archive.write(files[name], name)
        archive.write(ROOT / "sound/game25.wav", "game25.wav")
        archive.write(ROOT / "font/simsun.ttf", "simsun.ttf")
    print(f"Wrote {out.relative_to(ROOT)}: {len(names) + 2} files, {out.stat().st_size} bytes")


if __name__ == "__main__":
    main()
