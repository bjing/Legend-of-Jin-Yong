# 金庸群侠传 (Jinyong Legend)

A port of the SDL/Lua remake of 金庸群侠传, the Chinese wuxia RPG, to Linux and
Windows. The base game and an expansion mod are built from the same engine:

- 金庸群侠传 (base game)
- 苍龙逐日 (Canglong Zhuri, expansion mod)

## Requirements

- Podman or Docker with Linux container support
- GNU Make

All compilers and packaging tools are installed in the container images.

## Game assets

**This repository does not provide any game assets.** To play, you need your own
copy of the DOS version of 金庸群侠传, as either:

- the installed game folder (or a zip of it), or
- the game disc image (`.img`, `.iso` or `.cue`)

You don't need it to build. The game asks for it on first run.

The Canglong Zhuri mod is not part of the DOS game. It needs its own asset pack,
`canglong-zhuri-assets.zip`, which this repository does not provide either.

## Building

Run all commands from the project root.

### Linux

```sh
make -C linux appimage     # build/appimage/, one file each for the base game and mod
```

Run an AppImage directly, for example
`./build/appimage/jinyong-legend-v<version>-x86_64.AppImage`. The version comes
from `CONFIG.Version` in [config.lua](config.lua).

To build without packaging:

```sh
make -C linux              # build/linux/{original,clzr}/engine
```

These builds need the SDL and Lua runtime libraries on your system. See
[linux/README.md](linux/README.md) for those, save locations and system
requirements.

### Windows

Cross-compiled on Linux:

```sh
make -C windows            # build/windows/, one zip each for the base game and mod
```

See [windows/README.md](windows/README.md).

## Controls

| Key | Action |
|---|---|
| Arrows | Move, choose |
| Enter or Space | Confirm, interact |
| Esc | Menu, back |
| Alt+Enter | Toggle full screen |

## Testing

There is no working automated test for the Linux or Windows builds yet.

To look for memory errors on Linux, make a sanitizer build and play it (see
[linux/README.md](linux/README.md#sanitizer-build)).

`tools/test_fox_walk.py` holds the Canglong Zhuri story route tests.

```sh
python3 tools/test_fox_walk.py --list    # list the routes
```

> **Currently broken:** only `--list` works. Running routes fails because the
> script still reads the removed `mods/` folder through `build_clzr.MOD`. The
> Lua checks in `tests/` (`editor.lua`, `walk_host.lua`, `clzr_events.lua`) also
> need an unpacked `data/` or `mods/` folder.

[tests/README.md](tests/README.md) (in Chinese) describes the routes and options.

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
  the repository that freshlife001's was forked from.

Thank you to both.
