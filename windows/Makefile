# Run from the project root: make -C windows
CONTAINER_RUNTIME ?= $(shell command -v podman >/dev/null 2>&1 && echo podman || echo docker)
CONTAINER_IMAGE ?= jinyong-legend-windows-builder
# Preserve file ownership on Linux, including rootless Podman.
CONTAINER_RUN_FLAGS ?= $(if $(findstring podman,$(notdir $(CONTAINER_RUNTIME))),--userns=keep-id,--user $(shell id -u):$(shell id -g))
ROOT := $(abspath $(CURDIR)/..)

CROSS ?= x86_64-w64-mingw32-
CC := $(CROSS)gcc
WINDRES := $(CROSS)windres
PKG_CONFIG := $(CROSS)pkg-config
LUA_DIR ?= /opt/lua

EDITIONS := original clzr
# platform.c and video.c are shared with Linux.
SOURCES := $(addprefix ../src/,charset.c jymain.c list.c luafun.c mainmap.c piccache.c sdlfun.c \
	linux/platform.c linux/video.c linux/assets.c linux/dos.c linux/dosfont.c linux/xmi.c \
	windows/main.c windows/dialogs.c)
HEADERS := $(wildcard ../src/*.h ../src/linux/*.h) ../third_party/tsf.h
PACKAGES := sdl SDL_image SDL_ttf SDL_mixer minizip zlib
# See ../linux/Makefile.
ASSET_BASE_URL ?=
CFLAGS ?= -g -O2
ALL_CFLAGS = $(CFLAGS) -std=gnu11 -Wall -Wextra -I../src \
	-DASSET_BASE_URL=\"$(ASSET_BASE_URL)\" \
	-I$(LUA_DIR)/include $(shell $(PKG_CONFIG) --cflags $(PACKAGES))
LIBS = $(LUA_DIR)/lib/liblua.a $(shell $(PKG_CONFIG) --libs $(PACKAGES)) -lcomdlg32 -lshell32 -lole32 -lm
BUILD := ../build/windows

.PHONY: all engines stage package image container
.DEFAULT_GOAL := container

image:
	$(CONTAINER_RUNTIME) build -t $(CONTAINER_IMAGE) -f Dockerfile .

# The targets below run inside the container.
all: package

engines: $(EDITIONS:%=$(BUILD)/%/engine.exe)

stage:
	JY_BUILD=build/windows python3 ../linux/stage.py
	JY_BUILD=build/windows python3 ../linux/split.py

# One zip per edition, in ../build/windows.
package: engines stage
	python3 package.py

$(BUILD)/%/resources.o: app.rc app.manifest icon.py ../meta/logo.png ../mods/clzr/data/dragon.png
	@mkdir -p $(@D)
	python3 icon.py $* $(@D)/app.ico
	$(WINDRES) -I$(@D) -I. app.rc -o $@

$(BUILD)/original/engine.exe: $(SOURCES) $(HEADERS) $(BUILD)/original/resources.o
	$(CC) $(ALL_CFLAGS) $(SOURCES) $(BUILD)/original/resources.o -o $@ $(LDFLAGS) $(LIBS)

$(BUILD)/clzr/engine.exe: $(SOURCES) $(HEADERS) $(BUILD)/clzr/resources.o
	$(CC) $(ALL_CFLAGS) -DJY_CLZR $(SOURCES) $(BUILD)/clzr/resources.o -o $@ $(LDFLAGS) $(LIBS)

container: image
	$(CONTAINER_RUNTIME) run --rm --network=none $(CONTAINER_RUN_FLAGS) \
		-v "$(ROOT):/jinyong-legend-3ds:Z" $(CONTAINER_IMAGE) all "ASSET_BASE_URL=$(ASSET_BASE_URL)"
