# Compiles and packages the AppImages. An AppImage needs a glibc at least as new
# as the one it was built with, so this uses an older distribution than the
# development image: Debian 12 (glibc 2.36).
FROM docker.io/library/debian:bookworm

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates curl file gcc make libc6-dev pkg-config \
        libsdl1.2-compat-dev libsdl2-2.0-0 libsdl-image1.2-dev \
        libsdl-ttf2.0-dev libsdl-mixer1.2-dev liblua5.1-0-dev libminizip-dev zlib1g-dev python3-pil \
    && rm -rf /var/lib/apt/lists/*

# Packaging tools. They are AppImages themselves and a container has no FUSE,
# so unpack them.
RUN cd /opt \
    && curl -fsSL --retry 3 -o linuxdeploy \
        https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage \
    && curl -fsSL --retry 3 -o appimagetool \
        https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
    && curl -fsSL --retry 3 -o runtime-x86_64 \
        https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 \
    && sha256sum linuxdeploy appimagetool runtime-x86_64 \
    && echo "c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d  linuxdeploy" | sha256sum -c - \
    && echo "ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0  appimagetool" | sha256sum -c - \
    && echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  runtime-x86_64" | sha256sum -c - \
    && for tool in linuxdeploy appimagetool; do \
        chmod +x $tool \
        && ./$tool --appimage-extract >/dev/null \
        && mv squashfs-root $tool.dir \
        && ln -sf /opt/$tool.dir/AppRun /usr/local/bin/$tool \
        && rm $tool || exit 1; \
    done

WORKDIR /jinyong-legend-3ds
