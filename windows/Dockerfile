# Cross-compiles the Windows build and stages the game data.
ARG FEDORA_VERSION=44
FROM registry.fedoraproject.org/fedora:${FEDORA_VERSION}

RUN dnf install -y --setopt=install_weak_deps=False \
        make tar gzip xz binutils mingw64-zlib mingw64-gcc mingw64-binutils mingw64-pkg-config \
        mingw64-sdl12-compat mingw64-sdl2-compat mingw64-SDL3 \
        mingw64-SDL_image mingw64-SDL_ttf mingw64-SDL_mixer mingw64-minizip \
        python3 python3-pillow fluidsynth ffmpeg-free \
    && dnf clean all

# Fedora has no MinGW package for Lua 5.1, so build it as a static library.
ADD --checksum=sha256:2640fc56a795f29d28ef15e13c34a47e223960b0240e8cb0a82d9b0738695333 \
    https://www.lua.org/ftp/lua-5.1.5.tar.gz /tmp/lua.tar.gz
RUN mkdir -p /tmp/lua /opt/lua/include /opt/lua/lib \
    && tar -xzf /tmp/lua.tar.gz -C /tmp/lua --strip-components=1 \
    && cd /tmp/lua/src \
    && make liblua.a CC=x86_64-w64-mingw32-gcc AR="x86_64-w64-mingw32-ar rcu" \
        RANLIB=x86_64-w64-mingw32-ranlib \
    && cp lua.h luaconf.h lualib.h lauxlib.h /opt/lua/include/ \
    && cp liblua.a /opt/lua/lib/ \
    && rm -rf /tmp/lua /tmp/lua.tar.gz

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
ENTRYPOINT ["make", "-C", "windows"]
