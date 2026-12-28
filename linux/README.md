# Linux build

## Build

From the project root, with Podman or Docker installed:

```sh
make -C linux
```

This builds the tool image, then both editions:

```
build/linux/original/engine   build/linux/original/code/
build/linux/clzr/engine       build/linux/clzr/code/
```

Run it again after changing code or scripts.

The builds contain no game assets. On first run the original edition asks for the
DOS game (its folder, a zip or a CD image) or `jinyong-legend-dos.zip`; Canglong
Zhuri asks for `canglong-zhuri-assets.zip`.

## Run

The game is built in a container but runs on your system, which needs the
runtime libraries (Fedora 44):

```sh
sudo dnf install sdl12-compat SDL_image SDL_ttf SDL_mixer compat-lua-libs
build/linux/original/engine    # or build/linux/clzr/engine
```

| Key | Action |
|---|---|
| Arrows | Move, choose |
| Enter or Space | Confirm, interact |
| Esc | Menu, back |
| Alt+Enter | Full screen on and off |

- The window can be resized or maximised; the picture keeps its proportions.
- `JY_SCALE=3` sets the starting size as a multiple of 400x240 (default 2).
- Saves are in `~/.local/share/jinyong-legend/` and
  `~/.local/share/canglong-zhuri/`, or under `$XDG_DATA_HOME`.
- The engine takes another data directory as its first argument.

The 3DS bottom screen (map, zoom, restart button, editor) is not ported.

## AppImage

```sh
make -C linux appimage
```

This writes one self-contained file per edition to `build/appimage/`:

```
jinyong-legend-v<version>-x86_64.AppImage
canglong-zhuri-v<version>-x86_64.AppImage
```

Run one directly (`./jinyong-legend-v0.7.5-x86_64.AppImage`). `JY_SCALE` and
the save locations work as above.

- Needs x86-64 Linux with glibc 2.34 or newer, such as Ubuntu 22.04 or later.
- SDL and Lua are bundled. Desktop basics come from the system: ALSA
  (`libasound`), the Wayland client library and Mesa's `libgbm`.
- Without FUSE, add `--appimage-extract-and-run`.

## Sanitizer build

```sh
podman run --rm --userns=keep-id -v "$PWD:/jinyong-legend-3ds:Z" \
    jinyong-legend-linux-builder -B engines \
    "CFLAGS=-g -O1 -fsanitize=address,undefined"
```

Unaligned-access reports from `piccache.c` and `charset.c` are expected and
harmless on x86-64.

## Shared code

The engine in `src/` is shared with the 3DS build; Linux-only code is in
`src/linux/`. The 3DS Makefile does not look in subdirectories. After changing
anything directly in `src/`, or merging upstream, check both builds:

```sh
make -C linux
make package-container
```
