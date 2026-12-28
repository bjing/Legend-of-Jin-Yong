# Build and run with --platform linux/amd64 for the devkitARM toolchain.
ARG DEVKIT_IMAGE=docker.io/devkitpro/devkitarm:latest
FROM ${DEVKIT_IMAGE}

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential ca-certificates cmake curl ffmpeg libglib2.0-dev \
        libsndfile1-dev pkg-config python3-pil \
    && rm -rf /var/lib/apt/lists/*

# Build against this image's libc; dependencies are bundled in the archive.
RUN curl -fL --retry 3 \
        https://github.com/3DSGuy/Project_CTR/archive/refs/tags/makerom-v0.19.0.tar.gz \
        -o /tmp/makerom.tar.gz \
    && echo "446bd23919b7e9fa10540a784202d388a0b93ef4d7165f3990481edd2aa2f946  /tmp/makerom.tar.gz" | sha256sum -c - \
    && mkdir /tmp/makerom \
    && tar -xzf /tmp/makerom.tar.gz --strip-components=1 -C /tmp/makerom \
    && make -C /tmp/makerom/makerom deps \
    && make -C /tmp/makerom/makerom -j4 \
    && install -m 755 /tmp/makerom/makerom/bin/makerom /usr/local/bin/makerom \
    && rm -rf /tmp/makerom /tmp/makerom.tar.gz

# Debian bookworm's FluidSynth 2.3.1 can render some MIDI files indefinitely.
# 2.3.7 includes the upstream end-of-track fixes (FluidSynth issue #1257).
RUN curl -fL --retry 3 \
        https://github.com/FluidSynth/fluidsynth/archive/refs/tags/v2.3.7.tar.gz \
        -o /tmp/fluidsynth.tar.gz \
    && echo "38d1d910783ab67c07a4d859d1aa95525979ff352b927e25b1ae894c774bb4c4  /tmp/fluidsynth.tar.gz" | sha256sum -c - \
    && mkdir /tmp/fluidsynth \
    && tar -xzf /tmp/fluidsynth.tar.gz --strip-components=1 -C /tmp/fluidsynth \
    && cmake -S /tmp/fluidsynth -B /tmp/fluidsynth/build \
        -DCMAKE_BUILD_TYPE=Release -Denable-ladspa=OFF -Denable-network=OFF \
    && cmake --build /tmp/fluidsynth/build -j4 \
    && cmake --install /tmp/fluidsynth/build \
    && ldconfig \
    && rm -rf /tmp/fluidsynth /tmp/fluidsynth.tar.gz

# Keep tool configuration and caches out of the mounted checkout.
ENV XDG_CONFIG_HOME=/tmp/jinyong-config XDG_CACHE_HOME=/tmp/jinyong-cache
WORKDIR /jinyong-legend-3ds
ENTRYPOINT ["make"]
CMD ["package"]
