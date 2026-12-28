# Run from the project root: make -C linux <target>
CONTAINER_RUNTIME ?= $(shell command -v podman >/dev/null 2>&1 && echo podman || echo docker)
CONTAINER_IMAGE ?= jinyong-legend-linux-builder
# Preserve file ownership on Linux, including rootless Podman.
CONTAINER_RUN_FLAGS ?= $(if $(findstring podman,$(notdir $(CONTAINER_RUNTIME))),--userns=keep-id,--user $(shell id -u):$(shell id -g))
ROOT := $(abspath $(CURDIR)/..)

.PHONY: image stage stage-container

image:
	$(CONTAINER_RUNTIME) build -t $(CONTAINER_IMAGE) -f Dockerfile .

# Inside the container, or on a host with the tools installed.
stage:
	python3 stage.py

stage-container: image
	$(CONTAINER_RUNTIME) run --rm --network=none $(CONTAINER_RUN_FLAGS) \
		-v "$(ROOT):/jinyong-legend-3ds:Z" $(CONTAINER_IMAGE) stage
