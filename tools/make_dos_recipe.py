"""Write linux/dos-recipe.txt: how to rebuild data/ and sound/ from the DOS game.

Run it again only when data/ or sound/ changes:

    python3 tools/make_dos_recipe.py path/to/dos/game

The recipe holds locations, checksums and the few bytes the Lua remake changed.
src/linux/dos.c reads it.
"""
from pathlib import Path
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
# Banks the remake assembled from the DOS game's per-scene pictures.
ASSEMBLED = ("smap", "wmap", "thing")
# Per-slot saves and backups, which the game does not ship.
SKIPPED = {f"{kind}{slot}.grp" for kind in "rsd" for slot in range(1, 4)} | {"allsinbk.grp"}
# The ending scrolls up 200 rows, so these two KEND frames make the whole picture.
END_TOP, END_BOTTOM = 220, 0


def records(grp, idx):
    data, index = grp.read_bytes(), idx.read_bytes()
    start = 0
    for end, in struct.iter_unpack("<I", index[:len(index) // 4 * 4]):
        yield data[start:end]
        start = end


def patches(source, target):
    """Runs of bytes that differ, as offset and hex."""
    out, i = [], 0
    while i < len(target):
        if source[i] == target[i]:
            i += 1
            continue
        end = i
        while end < len(target) and source[end] != target[end] and end - i < 64:
            end += 1
        out.append(f"{i} {target[i:end].hex()}")
        i = end
    return out


def bank(files):
    """Every picture record in the DOS game, by content and by shape."""
    exact, similar = {}, {}
    for name, path in sorted(files.items()):
        if name.endswith(".grp"):
            index = files.get(name[:-4] + ".idx")
        elif name[:3] in ("smp", "wmp"):
            index = files.get(name[0] + "dx" + name[3:])
        else:
            continue
        if not index:
            continue
        for number, record in enumerate(records(path, index)):
            exact.setdefault(record, (name, number))
            similar.setdefault((len(record), record[:8]), []).append((name, number, record))
    return exact, similar


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    files = {p.name.lower(): p for p in Path(sys.argv[1]).iterdir() if p.is_file()}
    exact, similar = bank(files)
    lines = []
    for target in sorted((ROOT / "data").iterdir()):
        name = target.name
        if name in SKIPPED or Path(name).stem in ASSEMBLED:
            continue
        data = target.read_bytes()
        source = files[name].read_bytes()
        if len(source) != len(data):
            raise SystemExit(f"{name}: size differs from the DOS file")
        lines.append(f"F data/{name} {name} {zlib.crc32(data):08x}")
        lines += [f"b {patch}" for patch in patches(source, data)]
    for target in sorted((ROOT / "sound").glob("[ae]*.wav")):
        data = target.read_bytes()
        source = target.name if target.name in files else "e00.wav"
        if files[source].read_bytes() != data:
            raise SystemExit(f"{target.name}: no matching DOS sound")
        lines.append(f"F sound/{target.name} {source} {zlib.crc32(data):08x}")

    for stem in ASSEMBLED:
        grp = ROOT / f"data/{stem}.grp"
        rebuilt = list(records(grp, grp.with_suffix(".idx")))
        lines.append(f"G data/{stem} {zlib.crc32(grp.read_bytes()):08x} {len(rebuilt)}")
        literal = 0
        for record in rebuilt:
            if not record:
                lines.append("e")
                continue
            if record in exact:
                lines.append("r {} {}".format(*exact[record]))
                continue
            near = min(((sum(a != b for a, b in zip(record, r)), f, n, r)
                        for f, n, r in similar.get((len(record), record[:8]), [])),
                       default=None)
            if near and near[0] < len(record) // 5:
                _, f, n, source = near
                lines.append(f"p {f} {n} " + " ".join(patches(source, record)))
            else:
                lines.append(f"x {record.hex()}")
                literal += 1
        print(f"{stem}: {len(rebuilt)} records, {literal} not found in the DOS game")

    lines.append(f"E {END_TOP} {END_BOTTOM}")
    out = ROOT / "linux/dos-recipe.txt"
    out.write_text("\n".join(lines) + "\n", encoding="ascii", newline="\n")
    print(f"Wrote {out.relative_to(ROOT)} ({out.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
