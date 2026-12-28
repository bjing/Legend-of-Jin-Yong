# Linux build

## Build

From the project root, with Podman or Docker installed:

```sh
make -C linux
```

This builds the tool image, then both editions:

```
build/linux/original/engine   build/linux/original/data/
build/linux/clzr/engine       build/linux/clzr/data/
```

Run it again after changing code, scripts or assets.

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

- `JY_SCALE=3` sets the window size as a multiple of 400x240 (default 2).
- Saves are in `~/.local/share/jinyong-legend/` and
  `~/.local/share/canglong-zhuri/`, or under `$XDG_DATA_HOME`.
- The engine takes another data directory as its first argument.

The 3DS bottom screen (map, zoom, restart button, editor) is not ported.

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
