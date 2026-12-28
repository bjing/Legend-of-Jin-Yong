#!/bin/sh
# Runs inside the appimage.Dockerfile image, from the project root, after the
# game data has been staged. Writes one AppImage per edition to build/appimage.
set -eu

root=$(pwd)
out=$root/build/appimage
libdir=/usr/lib/$(gcc -print-multiarch)
version=$(sed -n 's/^CONFIG\.Version="\([0-9.]*\)".*/\1/p' config.lua)
[ -n "$version" ] || { echo "No CONFIG.Version in config.lua" >&2; exit 1; }

make -B -C linux engines BUILD=../build/appimage/obj \
    PACKAGES="sdl SDL_image SDL_ttf SDL_mixer lua5.1 minizip zlib" \
    ASSET_BASE_URL="${ASSET_BASE_URL:-}"

package() {
    edition=$1 name=$2 title=$3 icon=$4
    appdir=$out/$name.AppDir
    rm -rf "$appdir"
    mkdir -p "$appdir/usr/bin" "$appdir/usr/share/jinyong"
    cp -r "build/linux/$edition/code" "$appdir/usr/share/jinyong/code"

    # Desktop files and icons must be named after the application.
    cat > "$out/$name.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=$title
Exec=engine
Icon=$name
Categories=Game;RolePlaying;
Terminal=false
EOF
    python3 -I -c '
import sys
from PIL import Image
art = Image.open(sys.argv[1]).convert("RGBA")
art.thumbnail((256, 256))
canvas = Image.new("RGBA", (256, 256))
if art.width < 256 and art.height < 256:
    scale = 256 // max(art.size)
    art = art.resize((art.width * scale, art.height * scale), Image.Resampling.NEAREST)
canvas.paste(art, ((256 - art.width) // 2, (256 - art.height) // 2), art)
canvas.save(sys.argv[2])
' "$icon" "$out/$name.png"

    cat > "$out/AppRun" <<'EOF'
#!/bin/sh
here=$(dirname "$(readlink -f "$0")")
exec "$here/usr/bin/engine" "$@"
EOF
    chmod +x "$out/AppRun"

    # sdl12-compat loads SDL2 with dlopen(), so ldd cannot find it.
    # linuxdeploy assumes the system has libjack, but not every desktop does.
    # Debian's SDL_mixer needs it at startup even though the game never uses it.
    linuxdeploy --appdir "$appdir" \
        --executable "build/appimage/obj/$edition/engine" \
        --library "$libdir/libSDL2-2.0.so.0" \
        --library "$libdir/libjack.so.0" \
        --desktop-file "$out/$name.desktop" \
        --icon-file "$out/$name.png" \
        --custom-apprun "$out/AppRun"

    ARCH=x86_64 appimagetool --no-appstream --runtime-file /opt/runtime-x86_64 \
        "$appdir" "$out/$name-v$version-x86_64.AppImage"
    rm -rf "$appdir"
}

package original jinyong-legend "金庸群侠传" meta/logo.png
package clzr canglong-zhuri "苍龙逐日" mods/clzr/data/dragon.png

rm -rf "$out/obj" "$out/AppRun" "$out"/*.desktop "$out"/*.png
