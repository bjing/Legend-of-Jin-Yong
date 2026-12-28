# Windows build

## Build

Cross-compiled on Linux. From the project root, with Podman or Docker installed:

```sh
make -C windows
```

This writes one zip per edition to `build/windows/`:

```
jinyong-legend-v<version>-windows-x86_64.zip
canglong-zhuri-v<version>-windows-x86_64.zip
```

## Run

Extract the whole zip, then run the `.exe` inside it. It contains no game assets:
on first run the original edition asks for the DOS game (its folder, a zip or a CD
image) or `jinyong-legend-dos.zip`, and Canglong Zhuri asks for
`canglong-zhuri-assets.zip`. Needs 64-bit Windows;
saves under a non-English user name need Windows 10 1903 or later.

| Key | Action |
|---|---|
| Arrows | Move, choose |
| Enter or Space | Confirm, interact |
| Esc | Menu, back |
| Alt+Enter | Full screen on and off |

- Saves and `log.txt` are in `%APPDATA%\jinyong-legend\` and
  `%APPDATA%\canglong-zhuri\`.
- `JY_SCALE=3` sets the starting window size as a multiple of 400x240
  (default 2).

The 3DS bottom screen (map, zoom, restart button, editor) is not ported.

## Shared code

`src/windows/main.c` is the entry point. Logging and the window code come from
`src/linux/`, so check the Windows build after changing those.
