# Build and run with --platform linux/amd64 for the devkitARM toolchain.
ARG DEVKIT_IMAGE=docker.io/devkitpro/devkitarm:latest
FROM ${DEVKIT_IMAGE}

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential ca-certificates curl libminizip-dev libsdl1.2-dev libsdl-image1.2-dev libsdl-mixer1.2-dev liblua5.1-0-dev \
        libsdl-ttf2.0-dev pkg-config python3-pil xz-utils zlib1g-dev \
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

# The General MIDI soundfont used to render the DOS game's music on first run
# (GPL-2, from Debian's timgm6mb-soundfont).
ADD --checksum=sha256:034abdfb296d9353433513dad5dbdcab46425ee6008fc02fe7039b46e75edc54 \
    http://deb.debian.org/debian/pool/main/t/timgm6mb-soundfont/timgm6mb-soundfont_1.3-5_all.deb \
    /tmp/soundfont.deb
RUN mkdir -p /tmp/soundfont /opt/soundfont \
    && cd /tmp/soundfont && ar x /tmp/soundfont.deb && tar -xf data.tar.xz \
    && cp usr/share/sounds/sf2/TimGM6mb.sf2 /opt/soundfont/ \
    && cp usr/share/doc/timgm6mb-soundfont/copyright /opt/soundfont/ \
    && rm -rf /tmp/soundfont /tmp/soundfont.deb

# Keep tool configuration and caches out of the mounted checkout.
ENV XDG_CONFIG_HOME=/tmp/jinyong-config XDG_CACHE_HOME=/tmp/jinyong-cache
WORKDIR /jinyong-legend-3ds
ENTRYPOINT ["make"]
CMD ["package"]
