# Build tools for the Linux port. Match the Fedora release you run the game on.
ARG FEDORA_VERSION=44
FROM registry.fedoraproject.org/fedora:${FEDORA_VERSION}

RUN dnf install -y --setopt=install_weak_deps=False \
        gcc make pkgconf-pkg-config binutils tar xz zlib-devel \
        sdl12-compat-devel SDL_image-devel SDL_ttf-devel SDL_mixer-devel \
        compat-lua compat-lua-devel libasan libubsan \
        minizip-ng-compat-devel python3 python3-pillow fluidsynth ffmpeg-free \
    && dnf clean all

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

WORKDIR /jinyong-legend-3ds
ENTRYPOINT ["make", "-C", "linux"]
