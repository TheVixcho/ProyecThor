#!/usr/bin/env bash
set -e
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_ROOT"
PLATFORM="$1"

export PATH="$HOME/.local/bin:$HOME/.local/mingw-w64/bin:$PATH"

# Actualizar contador de compilación (Build Number) e inyectar en Version.h
BUILD_FILE="$PROJECT_ROOT/build_count.txt"
BUILD_NUM=1
if [ -f "$BUILD_FILE" ]; then
    BUILD_NUM=$(cat "$BUILD_FILE" | tr -d '[:space:]')
fi
BUILD_NUM=$((BUILD_NUM + 1))
echo -n "$BUILD_NUM" > "$BUILD_FILE"
# Versión: única fuente en CMakeLists.txt (project VERSION + PROYECTHOR_DEFAULT_SUFFIX)
PT_VER=$(grep -A2 'project(ProyecThor' CMakeLists.txt | grep -oE 'VERSION[[:space:]]+[0-9]+\.[0-9]+\.[0-9]+' | grep -oE '[0-9]+\.[0-9]+\.[0-9]+' | head -n1)
PT_SUFFIX=$(grep -oE 'set\(PROYECTHOR_DEFAULT_SUFFIX "[^"]*"' CMakeLists.txt | sed -E 's/.*"(.*)"/\1/' | head -n1)
IFS=. read -r PT_MAJ PT_MIN PT_PAT <<< "$PT_VER"
echo -e "\033[36m[BUILD] Compilando ProyecThor v${PT_VER}${PT_SUFFIX} - Build #$BUILD_NUM\033[0m"

for vdir in "$PROJECT_ROOT/build-win/generated" "$PROJECT_ROOT/build-linux/generated"; do
    if [ -d "$vdir" ]; then
        cat <<EOF > "$vdir/Version.h"
#pragma once

#define PROYECTHOR_VERSION_MAJOR ${PT_MAJ}
#define PROYECTHOR_VERSION_MINOR ${PT_MIN}
#define PROYECTHOR_VERSION_PATCH ${PT_PAT}
#define PROYECTHOR_VERSION_STRING "${PT_VER}${PT_SUFFIX}"
#define PROYECTHOR_BUILD_NUMBER $BUILD_NUM
EOF
    fi
done

ensure_slint_linux() {
    local SLINT_LINUX_DIR="$PROJECT_ROOT/src/vendor/sdk/slint-linux"
    if [ ! -f "$SLINT_LINUX_DIR/lib/cmake/Slint/SlintConfig.cmake" ]; then
        echo "[SDK] Descargando Slint C++ SDK 1.19.0 (Linux x86_64)..."
        mkdir -p "$SLINT_LINUX_DIR"
        curl -fSL --retry 3 "https://github.com/slint-ui/slint/releases/download/v1.19.0/Slint-cpp-1.19.0-Linux-x86_64.tar.gz" | tar -xz --strip-components=1 -C "$SLINT_LINUX_DIR"
    fi
}

ensure_slint_win() {
    local SLINT_WIN_DIR="$PROJECT_ROOT/src/vendor/sdk/slint-win"
    if [ ! -f "$SLINT_WIN_DIR/lib/cmake/Slint/SlintConfig.cmake" ]; then
        if ! command -v 7z >/dev/null 2>&1; then
            echo "[ERROR] Se requiere '7z' (p7zip) para extraer el SDK de Slint para Windows."
            echo "En Arch/CachyOS ejecuta: sudo pacman -S 7zip"
            exit 1
        fi
        echo "[SDK] Descargando Slint C++ SDK 1.19.0 (Windows x64)..."
        local TMP_DIR
        TMP_DIR="$(mktemp -d)"
        curl -fSL --retry 3 -o "$TMP_DIR/Slint-win64.exe" "https://github.com/slint-ui/slint/releases/download/v1.19.0/Slint-cpp-1.19.0-win64-MSVC-AMD64.exe"
        7z x "$TMP_DIR/Slint-win64.exe" "-o$TMP_DIR/extracted" -y >/dev/null
        local CFG
        CFG="$(find "$TMP_DIR/extracted" -name "SlintConfig.cmake" | head -n 1)"
        if [ -z "$CFG" ]; then
            rm -rf "$TMP_DIR"
            echo "[ERROR] No se encontró SlintConfig.cmake en el paquete de Slint Windows."
            exit 1
        fi
        local SDK_ROOT
        SDK_ROOT="$(dirname "$(dirname "$(dirname "$(dirname "$CFG")")")")"
        rm -rf "$SLINT_WIN_DIR"
        mkdir -p "$SLINT_WIN_DIR"
        cp -a "$SDK_ROOT"/. "$SLINT_WIN_DIR"/
        rm -rf "$SLINT_WIN_DIR/\$PLUGINSDIR" "$SLINT_WIN_DIR/Uninstall.exe" "$TMP_DIR"
        echo "[SDK] Slint Windows x64 SDK listo en $SLINT_WIN_DIR"
    fi
}

build_windows_mingw() {
    if ! command -v x86_64-w64-mingw32-gcc >/dev/null 2>&1; then
        echo "================================================================="
        echo "[ERROR] x86_64-w64-mingw32-gcc no está instalado en el sistema."
        echo "Para compilar ProyecThor para Windows en CachyOS/Arch, ejecuta:"
        echo "  sudo pacman -S mingw-w64-gcc"
        exit 1
    fi
    ensure_slint_linux
    ensure_slint_win

    # Si build-win/ viene de Windows (MSVC u otra ruta), límpialo antes de reconfigurar con MinGW.
    if [ -f "$PROJECT_ROOT/build-win/CMakeCache.txt" ]; then
        if ! grep -q "x86_64-w64-mingw32" "$PROJECT_ROOT/build-win/CMakeCache.txt" \
           || ! grep -q "CMAKE_HOME_DIRECTORY:INTERNAL=$PROJECT_ROOT" "$PROJECT_ROOT/build-win/CMakeCache.txt"; then
            echo "[BUILD] Detectada caché antigua/incompatible en build-win/ (MSVC o ruta distinta); limpiando..."
            rm -rf "$PROJECT_ROOT/build-win"
        fi
    fi

    cmake -B build-win -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$PROJECT_ROOT/toolchain-mingw.cmake" \
        -DSLINT_COMPILER="$PROJECT_ROOT/src/vendor/sdk/slint-linux/bin/slint-compiler"
    cmake --build build-win --target ProyecThor
}

case "$PLATFORM" in
    windows)
        build_windows_mingw
        ;;
    linux)
        ensure_slint_linux
        cmake -B build-linux -G Ninja
        cmake --build build-linux
        ;;
    windows-run)
        if [ ! -f "build-win/ProyecThor.exe" ] || [ ! -f "build-win/slint_cpp.dll" ]; then
            build_windows_mingw
        fi
        cd build-win
        SLINT_BACKEND="${SLINT_BACKEND:-winit-skia-software}" WINEDEBUG="${WINEDEBUG:--all}" wine ProyecThor.exe
        ;;
    linux-run)
        if [ ! -f "build-linux/ProyecThor" ]; then
            cmake -B build-linux -G Ninja
            cmake --build build-linux
        fi
        cd build-linux
        ./ProyecThor
        ;;
    flatpak)
        cmake -B build-linux -G Ninja
        cmake --build build-linux
        rm -rf build-flatpak/staging build-flatpak/app build-flatpak/repo
        mkdir -p build-flatpak/staging
        DESTDIR="$PROJECT_ROOT/build-flatpak/staging" cmake --install build-linux --prefix=/app
        
        FLATPAK_BIN="flatpak"
        if ! command -v flatpak >/dev/null 2>&1 && command -v flatpak-spawn >/dev/null 2>&1; then
            FLATPAK_BIN="flatpak-spawn --host flatpak"
        fi

        $FLATPAK_BIN build-init "$PROJECT_ROOT/build-flatpak/app" io.github.thevixcho.ProyecThor org.freedesktop.Sdk org.freedesktop.Platform 25.08
        cp -r "$PROJECT_ROOT/build-flatpak/staging/app"/* "$PROJECT_ROOT/build-flatpak/app/files/"
        if [ -d "$PROJECT_ROOT/build-flatpak/app/files/lib64" ] && [ ! -e "$PROJECT_ROOT/build-flatpak/app/files/lib" ]; then
            ln -s lib64 "$PROJECT_ROOT/build-flatpak/app/files/lib"
        fi
        $FLATPAK_BIN build-finish "$PROJECT_ROOT/build-flatpak/app" \
            --command=proyecthor \
            --share=ipc \
            --socket=x11 \
            --socket=wayland \
            --device=dri \
            --socket=pulseaudio \
            --share=network
        $FLATPAK_BIN build-export "$PROJECT_ROOT/build-flatpak/repo" "$PROJECT_ROOT/build-flatpak/app"
        $FLATPAK_BIN build-bundle "$PROJECT_ROOT/build-flatpak/repo" "$PROJECT_ROOT/ProyecThor.flatpak" io.github.thevixcho.ProyecThor
        echo "=========================================================="
        echo "[OK] Paquete generado con éxito: ProyecThor.flatpak"
        echo "Para instalarlo: flatpak install --user -y --bundle ProyecThor.flatpak"
        echo "Para ejecutarlo: flatpak run io.github.thevixcho.ProyecThor"
        echo "=========================================================="
        ;;
    flatpak-run)
        if [ ! -f "ProyecThor.flatpak" ]; then
            "$0" flatpak
        fi
        FLATPAK_BIN="flatpak"
        if ! command -v flatpak >/dev/null 2>&1 && command -v flatpak-spawn >/dev/null 2>&1; then
            FLATPAK_BIN="flatpak-spawn --host flatpak"
        fi
        $FLATPAK_BIN install --user -y --bundle "$PROJECT_ROOT/ProyecThor.flatpak"
        $FLATPAK_BIN run io.github.thevixcho.ProyecThor
        ;;
    appimage)
        cmake -B build-linux -G Ninja
        cmake --build build-linux
        rm -rf build-appimage
        mkdir -p build-appimage/AppDir
        DESTDIR="$PROJECT_ROOT/build-appimage/AppDir" cmake --install build-linux --prefix=/usr
        cp "$PROJECT_ROOT/packaging/io.github.thevixcho.ProyecThor.desktop" "$PROJECT_ROOT/build-appimage/AppDir/"
        cp "$PROJECT_ROOT/packaging/proyecthor.png" "$PROJECT_ROOT/build-appimage/AppDir/io.github.thevixcho.ProyecThor.png"
        cp "$PROJECT_ROOT/packaging/proyecthor.png" "$PROJECT_ROOT/build-appimage/AppDir/.DirIcon"

        cat << 'EOF' > "$PROJECT_ROOT/build-appimage/AppDir/AppRun"
#!/bin/sh
set -e
HERE="$(dirname "$(readlink -f "$0")")"
export PATH="${HERE}/usr/bin:${PATH}"
export LD_LIBRARY_PATH="${HERE}/usr/lib/proyecthor:${HERE}/usr/lib64/proyecthor:${HERE}/usr/lib:${HERE}/usr/lib64:${LD_LIBRARY_PATH}"

if [ -d "${HERE}/usr/lib/proyecthor" ]; then
    cd "${HERE}/usr/lib/proyecthor"
elif [ -d "${HERE}/usr/lib64/proyecthor" ]; then
    cd "${HERE}/usr/lib64/proyecthor"
fi

exec ./ProyecThor "$@"
EOF
        chmod +x "$PROJECT_ROOT/build-appimage/AppDir/AppRun"

        if [ -d "$PROJECT_ROOT/build-appimage/AppDir/usr/lib64/proyecthor" ] && [ ! -e "$PROJECT_ROOT/build-appimage/AppDir/usr/lib/proyecthor" ]; then
            mkdir -p "$PROJECT_ROOT/build-appimage/AppDir/usr/lib"
            ln -s ../lib64/proyecthor "$PROJECT_ROOT/build-appimage/AppDir/usr/lib/proyecthor"
        fi

        APPIMAGETOOL="/home/vixcho/.local/bin/appimagetool"
        if ! command -v appimagetool >/dev/null 2>&1 && [ ! -f "$APPIMAGETOOL" ]; then
            mkdir -p /home/vixcho/.local/bin
            curl -L -o "$APPIMAGETOOL" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage
            chmod +x "$APPIMAGETOOL"
        fi

        APPIMAGETOOL_CMD="appimagetool"
        if [ -f "$APPIMAGETOOL" ]; then
            APPIMAGETOOL_CMD="$APPIMAGETOOL"
        fi

        if command -v flatpak-spawn >/dev/null 2>&1; then
            flatpak-spawn --host env ARCH=x86_64 "$APPIMAGETOOL_CMD" -n -u "gh-releases-zsync|TheVixcho|ProyecThor|latest|ProyecThor-*x86_64.AppImage.zsync" "$PROJECT_ROOT/build-appimage/AppDir" "$PROJECT_ROOT/ProyecThor-x86_64.AppImage"
        else
            env ARCH=x86_64 "$APPIMAGETOOL_CMD" -n -u "gh-releases-zsync|TheVixcho|ProyecThor|latest|ProyecThor-*x86_64.AppImage.zsync" "$PROJECT_ROOT/build-appimage/AppDir" "$PROJECT_ROOT/ProyecThor-x86_64.AppImage"
        fi

        echo "=========================================================="
        echo "[OK] AppImage generado con éxito: ProyecThor-x86_64.AppImage"
        echo "Para ejecutarlo: ./ProyecThor-x86_64.AppImage"
        echo "=========================================================="
        ;;
    appimage-run)
        if [ ! -f "ProyecThor-x86_64.AppImage" ]; then
            "$0" appimage
        fi
        if command -v flatpak-spawn >/dev/null 2>&1; then
            flatpak-spawn --host "$PROJECT_ROOT/ProyecThor-x86_64.AppImage"
        else
            "$PROJECT_ROOT/ProyecThor-x86_64.AppImage"
        fi
        ;;
    *)
        echo "Uso: $0 {linux|windows|linux-run|windows-run|flatpak|flatpak-run|appimage|appimage-run}"
        exit 1
        ;;
esac