# Build tools for the Linux port. Match the Fedora release you run the game on.
ARG FEDORA_VERSION=44
FROM registry.fedoraproject.org/fedora:${FEDORA_VERSION}

RUN dnf install -y --setopt=install_weak_deps=False \
        gcc make pkgconf-pkg-config \
        sdl12-compat-devel SDL_image-devel SDL_ttf-devel SDL_mixer-devel \
        compat-lua compat-lua-devel libasan libubsan \
        python3 python3-pillow fluidsynth ffmpeg-free \
    && dnf clean all

WORKDIR /jinyong-legend-3ds
ENTRYPOINT ["make", "-C", "linux"]
