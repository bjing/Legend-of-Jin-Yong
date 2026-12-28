# 金庸群侠传 (Jinyong Legend)

A port of the SDL/Lua remake of 金庸群侠传, the Chinese wuxia RPG, to the
Nintendo 3DS, Linux and Windows. The base game and an expansion mod are built from the same engine:

| Game | 3DS file name | Make target |
|---|---|---|
| 金庸群侠传 (base game) | `jinyong-legend-3ds` | `cia` |
| 苍龙逐日 (Canglong Zhuri, expansion mod) | `canglong-zhuri-3ds` | `clzr-cia` |

The 3DS version also has a bottom-screen map and a stat editor. These are not
ported to Linux or Windows.

## Requirements

- Podman or Docker with Linux container support
- GNU Make (optional for the 3DS build, see [BUILDING.md](BUILDING.md))

All compilers and packaging tools are installed in the container images.

## Game assets

Game art, sound, maps and dialogue are **not** in this repository.

- **3DS builds** need the asset zips before you build:

  ```
  assets/jinyong-legend-dos.zip       # base game
  assets/canglong-zhuri-assets.zip    # Canglong Zhuri mod
  ```

- **Linux and Windows builds** need no assets. The game asks for them on first
  run.

## Building

Run all commands from the project root.

### Nintendo 3DS

```sh
make package-container             # base game and mod
make package-container-original    # base game only
make package-container-clzr        # Canglong Zhuri mod only
```

Each build produces a `.cia` installer and `.3ds`/`.cci` cartridge images (the
two images are identical). They are written to the project root, with versioned
copies in `build/v<version>/`. The version comes from `CONFIG.Version` in
[config.lua](config.lua).

Install the `.cia` on a console, or open the `.cci` or `.3ds` file in an emulator
such as Azahar.

For Docker commands without Make, native devkitARM builds and configuration
options, see [BUILDING.md](BUILDING.md).

### Linux

```sh
make -C linux              # build/linux/{original,clzr}/engine
make -C linux appimage     # build/appimage/, one file each for the base game and mod
```

To run a non-AppImage build you need the SDL and Lua runtime libraries. See
[linux/README.md](linux/README.md).

### Windows

Cross-compiled on Linux:

```sh
make -C windows            # build/windows/, one zip each for the base game and mod
```

See [windows/README.md](windows/README.md).

## Controls (Linux and Windows)

| Key | Action |
|---|---|
| Arrows | Move, choose |
| Enter or Space | Confirm, interact |
| Esc | Menu, back |
| Alt+Enter | Toggle full screen |

## Testing

The tests need the asset zips or the unpacked game data. Run them from the
project root.

### Text and packaging check

Checks the Lua sources, the packaged Chinese text and the dialogue index for the
base game and the mod. It needs both asset zips. To run it in the 3DS build image:

```sh
make container-image
podman run --rm --network=none --userns=keep-id \
    -v "$PWD:/jinyong-legend-3ds:Z" --entrypoint python3 \
    jinyong-legend-3ds-builder tools/test_game.py
```

With Docker, replace `--userns=keep-id` with `--user "$(id -u):$(id -g)"`.

### Emulator save and load test

Starts a new Canglong Zhuri game, saves, and reloads from the title screen. Build
with `make package-container-clzr` first, then run on the host:

```sh
python3 tools/test_game.py --emulator
```

This needs Python 3 with Pillow, the native tools used to convert the base
game's assets (see [BUILDING.md](BUILDING.md#native-build)), RetroArch with
the Azahar core, `ctrtool` and `makerom`. Set `RETROARCH`, `AZAHAR_CORE`,
`CTRTOOL` or `MAKEROM` if they are not found. Logs from a failed run are kept in
`build/clzr/regression-*`.

### Story route tests

`tools/test_fox_walk.py` plays through the Canglong Zhuri story routes, either in
plain Lua 5.4 (`--host`) or in Azahar.

```sh
python3 tools/test_fox_walk.py --list    # list the routes
```

> **Currently broken:** only `--list` works. Running routes fails because the
> script still reads the removed `mods/` folder through `build_clzr.MOD`. The
> Lua checks in `tests/` (`editor.lua`, `walk_host.lua`, `clzr_events.lua`) also
> need an unpacked `data/` or `mods/` folder.

[tests/README.md](tests/README.md) (in Chinese) describes the routes and options.

## Troubleshooting (3DS)

- **Logs:** `/3ds/jinyong-legend/logs/game.log` on the SD card.
- **No sound in Citra:** use HLE audio mode, then check the latest `[AUDIO]` line
  in the log.
- **Canglong Zhuri saves:** if the save archive cannot be opened, saves go to
  `/3ds/canglong-zhuri-saves/`.

## Project layout

| Path | Contents |
|---|---|
| `src/` | Shared C engine; `src/linux/` and `src/windows/` hold platform code |
| `script/` | Game logic and events in Lua |
| `linux/`, `windows/` | Desktop build files |
| `tools/` | Packaging and test scripts |
| `tests/` | Lua test drivers |
| `doc/` | Lua and scripting API references (mostly Chinese) |

Lua sources and dialogue are UTF-8. The build converts them to GBK for the
engine.

## Acknowledgements

This project builds on the work of others:

- [freshlife001/jinyong-legend-3ds](https://github.com/freshlife001/jinyong-legend-3ds),
  the repository this one was forked from.
- [t2meng/jinyong-legend-3ds](https://github.com/t2meng/jinyong-legend-3ds),
  the 3DS port that freshlife001's repository was forked from.

Thank you to both.
