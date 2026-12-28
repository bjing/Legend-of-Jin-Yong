"""Zip each edition's engine, DLLs and staged data into build/windows/."""
from pathlib import Path
import re
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/windows"
DLLS = Path("/usr/x86_64-w64-mingw32/sys-root/mingw/bin")
EDITIONS = {"original": "jinyong-legend", "clzr": "canglong-zhuri"}
# sdl12-compat and sdl2-compat load these at run time, so no import table names them.
LOADED_AT_RUN_TIME = ["SDL2.dll", "SDL3.dll"]


def imports(binary):
    output = subprocess.run(["x86_64-w64-mingw32-objdump", "-p", str(binary)],
                            check=True, capture_output=True, text=True).stdout
    return re.findall(r"DLL Name: (\S+)", output)


def required_dlls(engine):
    # Anything not in the MinGW directory is part of Windows.
    available = {path.name.lower(): path for path in DLLS.glob("*.dll")}
    found = {}
    pending = imports(engine) + LOADED_AT_RUN_TIME
    while pending:
        name = pending.pop().lower()
        if name in available and name not in found:
            found[name] = available[name]
            pending += imports(available[name])
    missing = [name for name in LOADED_AT_RUN_TIME if name.lower() not in found]
    if missing:
        raise SystemExit(f"Missing from {DLLS}: {', '.join(missing)}")
    return sorted(found.values())


def main():
    config = (ROOT / "config.lua").read_text(encoding="utf-8")
    version = re.search(r'^CONFIG\.Version="([0-9.]+)"', config, re.MULTILINE).group(1)
    for edition, name in EDITIONS.items():
        engine = BUILD / edition / "engine.exe"
        data = BUILD / edition / "data"
        target = BUILD / f"{name}-v{version}-windows-x86_64.zip"
        with ZipFile(target, "w", ZIP_DEFLATED) as archive:
            archive.write(engine, f"{name}/{name}.exe")
            for dll in required_dlls(engine):
                archive.write(dll, f"{name}/{dll.name}")
            for path in sorted(data.rglob("*")):
                if path.is_file():
                    archive.write(path, f"{name}/data/{path.relative_to(data).as_posix()}")
        print(f"Wrote {target.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
