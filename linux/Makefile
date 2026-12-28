# Run from the project root: make -C linux <target>
CONTAINER_RUNTIME ?= $(shell command -v podman >/dev/null 2>&1 && echo podman || echo docker)
CONTAINER_IMAGE ?= jinyong-legend-linux-builder
APPIMAGE_IMAGE ?= jinyong-legend-appimage-builder
# Preserve file ownership on Linux, including rootless Podman.
CONTAINER_RUN_FLAGS ?= $(if $(findstring podman,$(notdir $(CONTAINER_RUNTIME))),--userns=keep-id,--user $(shell id -u):$(shell id -g))
ROOT := $(abspath $(CURDIR)/..)

EDITIONS := original clzr
SOURCES := $(addprefix ../src/,charset.c jymain.c list.c luafun.c mainmap.c piccache.c sdlfun.c) \
	$(wildcard ../src/linux/*.c)
HEADERS := $(wildcard ../src/*.h ../src/linux/*.h) ../third_party/tsf.h
PACKAGES := sdl SDL_image SDL_ttf SDL_mixer lua-5.1 minizip zlib
# Where first run can download <name>-dos.zip or <name>-assets.zip from, without
# the file name. Leave empty to offer only local files.
ASSET_BASE_URL ?=
CFLAGS ?= -g -O2
# Discard unused functions, as the 3DS link does: list.c has dead code that
# calls a list_empty() which is not defined anywhere.
ALL_CFLAGS = $(CFLAGS) -std=gnu11 -ffunction-sections -Wl,--gc-sections -Wall -Wextra -I../src \
	-DASSET_BASE_URL=\"$(ASSET_BASE_URL)\" $(shell pkg-config --cflags $(PACKAGES))
LIBS = $(shell pkg-config --libs $(PACKAGES)) -lm
BUILD := ../build/linux

.PHONY: all engines image stage split container stage-container
.DEFAULT_GOAL := container

image:
	$(CONTAINER_RUNTIME) build -t $(CONTAINER_IMAGE) -f Dockerfile .

# Inside the container, or on a host with the tools installed.
stage:
	python3 stage.py

# Separate the staged data into the program's scripts and the asset packs.
split: stage
	python3 split.py

stage-container: image
	$(CONTAINER_RUNTIME) run --rm --network=none $(CONTAINER_RUN_FLAGS) \
		-v "$(ROOT):/jinyong-legend-3ds:Z" $(CONTAINER_IMAGE) split

# Inside the container: everything needed to run both editions.
all: engines stage

engines: $(EDITIONS:%=$(BUILD)/%/engine)

$(BUILD)/original/engine: $(SOURCES) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) $(SOURCES) -o $@ $(LDFLAGS) $(LIBS)

$(BUILD)/clzr/engine: $(SOURCES) $(HEADERS)
	@mkdir -p $(@D)
	$(CC) $(ALL_CFLAGS) -DJY_CLZR $(SOURCES) -o $@ $(LDFLAGS) $(LIBS)

container: image
	$(CONTAINER_RUNTIME) run --rm --network=none $(CONTAINER_RUN_FLAGS) \
		-v "$(ROOT):/jinyong-legend-3ds:Z" $(CONTAINER_IMAGE) all

# One self-contained file per edition, in ../build/appimage. Data is staged in
# the Fedora image, then compiled and packaged on an older distribution.
.PHONY: appimage
appimage: stage-container
	$(CONTAINER_RUNTIME) build -t $(APPIMAGE_IMAGE) -f appimage.Dockerfile .
	$(CONTAINER_RUNTIME) run --rm --network=none $(CONTAINER_RUN_FLAGS) \
		-v "$(ROOT):/jinyong-legend-3ds:Z" --entrypoint sh \
		-e "ASSET_BASE_URL=$(ASSET_BASE_URL)" $(APPIMAGE_IMAGE) linux/appimage.sh
