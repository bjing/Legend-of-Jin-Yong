# Linux port plan

## Goal

Play both editions (original and Canglong Zhuri) on 64-bit Linux, built in a
container, with the 3DS build unaffected and upstream merges still manageable.
AppImage packaging comes last.

Not in the first version: the bottom screen (map, zoom, restart button, editor),
gamepad support, higher-resolution UI, MPEG playback.

## Rules

- New code goes in `src/linux/`, build files in `linux/`.
- Existing files stay where they are. Edit them only with small
  `#ifdef __3DS__` guards or small hooks.
- The 3DS Makefile only compiles files directly in `src/`, so `src/linux/`
  is invisible to it.
- Each phase gets its own branch off `feat/linux-port` (for example
  `feat/linux-docker`) and is merged back before the next starts.

## Layout

```
src/linux/
  main.c          startup, data and save directories, main loop
  platform.c      logging, sound init/close stubs, CommitSave
linux/
  Makefile        builds the engine and stages game data
  Dockerfile      Fedora 44: compiler, -devel packages, staging tools
  README.md       how to build and run, which files are shared
build/linux/<edition>/
  engine          binary
  data/           staged config, scripts, assets
```

## Phases

Each phase ends with a check that must pass before the next starts.

### 0. Baseline

- `feat/linux-port` starts from `master`.
- Run `make package-container` and keep the results for comparison.
- Run `python3 tools/test_fox_walk.py --host` and record what passes.

**Check:** both CIAs build, and the existing test results are known.

**Result (2026-12-28, at `f108330`):** both editions built with
`make package-container`; all 54 host routes passed.

### 1. Container and data staging

- `linux/Dockerfile` with gcc, make, `sdl12-compat-devel`, `SDL_image-devel`,
  `SDL_ttf-devel`, `SDL_mixer-devel`, `compat-lua-devel`, Python 3, Pillow,
  FluidSynth and FFmpeg.
- Stage data by reusing `stage()` from `tools/stage_romfs.py` and
  `tools/build_clzr.py`. This keeps the UTF-8 to GBK script conversion the same
  on both platforms.

**Check:** both editions stage into `build/linux/<edition>/data`.

### 2. Compile and link

| File | Change |
|---|---|
| `jymain.h` | Guard `<3ds.h>`. Use `SDL_mixer.h` instead of `sound.h` off 3DS. |
| `jymain.c` | Guard `main()`, `CommitSave`, startup logging and `svcOutputDebugString`. |
| `sdlfun.c` | Guard or stub `soundInit()` and `soundClose()`. |

- Leave out `sound.c`, `WavLib.c`, `bottommap.c`, `diagnostics.c`, `map_png.s`.
- Build with `-Wall -Wextra` and review pointer and integer size warnings.

**Check:** the engine links in the container, and both CIAs still build.

### 3. Boot to the title screen

- Run from inside the data directory, and have staging make `CurrentPath`
  relative in its copy of `config.lua`. The shared file stays unchanged.
- Save to `~/.local/share/jinyong-legend/` and
  `~/.local/share/canglong-zhuri/`, honouring `XDG_DATA_HOME`.
- Set `CONFIG.SkipLegacyImport` so the 3DS save import doesn't run.

**Check:** the title screen shows with correct Chinese text on Fedora.

### 4. Playable

- **Audio:** `sdlfun.c` passes values that suit the 3DS shim but not SDL_mixer.
  - `Mix_OpenAudio` gets format `0` and 11025 Hz. Use `MIX_DEFAULT_FORMAT` and
    22050 Hz.
  - `Mix_PlayMusic(..., 1)` loops on 3DS but plays once in SDL_mixer. Use `-1`.
- **Input:** arrows, Enter, Space, Esc, held-key repeat, closing the window.
  SDL 1.2 key codes should match the values already in `jyconst.lua`.
- **Window:** scale 400x240 by a whole number (2x or 3x).

**Check:** in both editions, start a new game, walk the world map, enter a
scene, talk, fight, save, quit and load.

### 5. Hardening

- Play through with AddressSanitizer and UndefinedBehaviorSanitizer enabled.
- Run `tests/display_stress.lua` and `tests/title_roundtrip.lua` if they work
  outside the emulator.
- Add `make linux` and `make linux-container` entry points if they can be added
  without disturbing the existing container targets.

**Check:** no sanitizer reports during a normal session.

**Result (2026-12-28):** headless runs covering new game, save, load and a
battle showed no AddressSanitizer errors. UndefinedBehaviorSanitizer reports
unaligned access in `piccache.c` and `charset.c`, left as is. The two emulator
tests and root Makefile targets were not done; use `make -C linux`.

### 6. AppImage

- Bundle the engine, staged data, SDL libraries and Lua, one AppImage per
  edition.
- Build on an older distribution than Fedora 44 if it must run elsewhere,
  because glibc is only backward compatible.

**Check:** runs on a clean system without the SDL or Lua packages.

**Result (2026-12-28):** built on Debian 12 with `make -C linux appimage`. Both
editions started and played on clean Fedora 44, Ubuntu 24.04 and Ubuntu 22.04
containers.
Audio and Wayland have not been checked on a real desktop.

## Risks

- **64-bit bugs.** The engine has only been built for 32-bit on 3DS recently.
  Compiler warnings and sanitizers are the main defence.
- **`sdl12-compat` differences** from the 3DS SDL port, mainly alpha blending
  and colour keys. Compare screenshots with the emulator.
- **Package availability.** Package names are unverified until the image in
  phase 1 builds.

## Merging upstream

- Merge upstream into `master` often, then merge `master` into
  `feat/linux-port`. Merge rather than rebase.
- After each merge, build both platforms.
- Likely conflict points: `jymain.c`, `jymain.h`, `sdlfun.c`, `config.lua`.
