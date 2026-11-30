#!/usr/bin/env bash
set -euo pipefail

# Builds a self-contained x86_64 AppImage (bundling Qt 6, KF6 Kirigami, QML modules,
# and QtWebEngine resources/QtWebEngineProcess) inside a Debian Trixie container.

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIST_DIR="${ROOT_DIR}/dist_pkgs"
TOOLS_DIR="${ROOT_DIR}/packaging/tools"
IMAGE="${APPIMAGE_BUILD_IMAGE:-docker.io/library/debian:trixie}"
VERSION="$(sed -nE 's/^[[:space:]]*VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "${ROOT_DIR}/CMakeLists.txt" | head -n 1)"

if command -v podman >/dev/null 2>&1; then
    RUNTIME="podman"
elif command -v docker >/dev/null 2>&1; then
    RUNTIME="docker"
else
    echo "Error: podman or docker is required to build the AppImage." >&2
    exit 1
fi

mkdir -p "${DIST_DIR}" "${TOOLS_DIR}"

echo "==> Building AppImage (${VERSION}) using ${RUNTIME} (${IMAGE})"
"${RUNTIME}" run --rm \
    -v "${ROOT_DIR}:/src:z,ro" \
    -v "${DIST_DIR}:/out:z" \
    -v "${TOOLS_DIR}:/tools:z" \
    -e "VERSION=${VERSION}" \
    -e "APPIMAGE_EXTRACT_AND_RUN=1" \
    "${IMAGE}" \
    bash -lc '
        set -euo pipefail
        export DEBIAN_FRONTEND=noninteractive
        apt-get update
        apt-get install -y --no-install-recommends \
            ca-certificates curl file cmake ninja-build g++ pkg-config patchelf desktop-file-utils imagemagick \
            qt6-base-dev qt6-declarative-dev qt6-svg-dev qt6-webengine-dev qt6-wayland \
            qt6-qpa-plugins qt6-svg-plugins \
            extra-cmake-modules libkirigami-dev \
            qml6-module-org-kde-kirigami qml6-module-qtquick-controls \
            qml6-module-qtquick-dialogs qml6-module-qtquick-layouts \
            qml6-module-qtquick-templates qml6-module-qtquick-window \
            qml6-module-qtquick-shapes qml6-module-qtquick-effects \
            qml6-module-qtqml-workerscript qml6-module-qtqml-models

        cmake -S /src -B /tmp/build-appimage -G Ninja \
            -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_INSTALL_PREFIX=/usr \
            -DBUILD_TESTING=OFF
        cmake --build /tmp/build-appimage

        APPDIR=/tmp/AppDir
        rm -rf "${APPDIR}"
        DESTDIR="${APPDIR}" cmake --install /tmp/build-appimage

        # Prepare 256x256 top-level icon for AppImage metadata
        convert /src/resources/logo.png -alpha on -filter Lanczos -resize 256x256 -strip "PNG32:${APPDIR}/openorbital.png"
        cp "${APPDIR}/usr/share/applications/openorbital.desktop" "${APPDIR}/openorbital.desktop"

        # Download linuxdeploy, qt plugin, and appimagetool (cached in /tools; APPIMAGE_EXTRACT_AND_RUN=1 avoids FUSE)
        export APPIMAGE_EXTRACT_AND_RUN=1
        export PATH="/tools:${PATH}"
        if [ ! -x /tools/linuxdeploy ]; then
            curl -fL -o /tools/linuxdeploy "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
            chmod +x /tools/linuxdeploy
        fi
        if [ ! -x /tools/linuxdeploy-plugin-qt ]; then
            curl -fL -o /tools/linuxdeploy-plugin-qt "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage"
            chmod +x /tools/linuxdeploy-plugin-qt
        fi
        if [ ! -x /tools/appimagetool ]; then
            curl -fL -o /tools/appimagetool "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage"
            chmod +x /tools/appimagetool
        fi

        export QMAKE=/usr/bin/qmake6
        export QML_SOURCES_PATHS=/src/src/qml
        export EXTRA_QT_PLUGINS="svg;tls;wayland-shell-integration;wayland-graphics-integration-client;xcbglintegrations"
        export EXTRA_PLATFORM_PLUGINS="libqwayland-generic.so;libqxcb.so"
        export NO_STRIP=1

        /tools/linuxdeploy \
            --appdir "${APPDIR}" \
            --desktop-file "${APPDIR}/usr/share/applications/openorbital.desktop" \
            --icon-file "${APPDIR}/openorbital.png" \
            --plugin qt

        # Ensure Kirigami QML modules, Wayland EGL graphics integration, and QtWebEngine runtime assets are bundled
        QT_QML_SRC=/usr/lib/x86_64-linux-gnu/qt6/qml
        QT_PLUGINS_SRC=/usr/lib/x86_64-linux-gnu/qt6/plugins
        QT_LIBEXEC_SRC=/usr/lib/qt6/libexec
        QT_DATA_SRC=/usr/share/qt6

        mkdir -p "${APPDIR}/usr/qml/org/kde" "${APPDIR}/usr/plugins" "${APPDIR}/usr/libexec" "${APPDIR}/usr/resources" "${APPDIR}/usr/translations"
        if [ -d "${QT_PLUGINS_SRC}/wayland-graphics-integration-client" ]; then
            cp -a "${QT_PLUGINS_SRC}/wayland-graphics-integration-client" "${APPDIR}/usr/plugins/"
        fi
        if [ -d "${QT_QML_SRC}/org/kde/kirigami" ]; then
            cp -a "${QT_QML_SRC}/org/kde/kirigami" "${APPDIR}/usr/qml/org/kde/"
        fi
        if [ -d "${QT_QML_SRC}/QtQuick/Dialogs" ]; then
            mkdir -p "${APPDIR}/usr/qml/QtQuick"
            cp -a "${QT_QML_SRC}/QtQuick/Dialogs" "${APPDIR}/usr/qml/QtQuick/"
        fi
        if [ -x "${QT_LIBEXEC_SRC}/QtWebEngineProcess" ]; then
            cp -a "${QT_LIBEXEC_SRC}/QtWebEngineProcess" "${APPDIR}/usr/libexec/"
        fi
        if [ -d "${QT_DATA_SRC}/resources" ]; then
            cp -a "${QT_DATA_SRC}/resources/." "${APPDIR}/usr/resources/"
        fi
        if [ -d "${QT_DATA_SRC}/translations/qtwebengine_locales" ]; then
            cp -a "${QT_DATA_SRC}/translations/qtwebengine_locales" "${APPDIR}/usr/translations/"
        fi

        # Re-run linuxdeploy to pull any shared libraries needed by the copied Kirigami / Wayland / WebEngine binaries
        EXTRA_LIBS=()
        while IFS= read -r -d "" sofile; do
            EXTRA_LIBS+=(--library "${sofile}")
        done < <(find "${APPDIR}/usr/qml/org/kde/kirigami" "${APPDIR}/usr/plugins/wayland-graphics-integration-client" -name "*.so*" -print0 2>/dev/null)
        if [ -x "${APPDIR}/usr/libexec/QtWebEngineProcess" ]; then
            /tools/linuxdeploy \
                --appdir "${APPDIR}" \
                --executable "${APPDIR}/usr/libexec/QtWebEngineProcess" \
                "${EXTRA_LIBS[@]}" || true
        fi

        # Custom AppRun wiring Qt6, QML, and QtWebEngine paths inside the AppImage
        rm -f "${APPDIR}/AppRun"
        cat > "${APPDIR}/AppRun" << '\''APPRUN'\''
#!/usr/bin/env bash
set -euo pipefail
HERE="$(dirname "$(readlink -f "${0}")")"
# Isolate from host Qt5/Qt6 platform themes (e.g. KDE Qt 6.12 plugins on openSUSE)
unset QT_QPA_PLATFORMTHEME
unset QT_STYLE_OVERRIDE
export LD_LIBRARY_PATH="${HERE}/usr/lib:${LD_LIBRARY_PATH:-}"
export QT_PLUGIN_PATH="${HERE}/usr/plugins"
export QML_IMPORT_PATH="${HERE}/usr/qml"
export QML2_IMPORT_PATH="${HERE}/usr/qml"
export QTWEBENGINEPROCESS_PATH="${HERE}/usr/libexec/QtWebEngineProcess"
export QTWEBENGINE_RESOURCES_PATH="${HERE}/usr/resources"
export QTWEBENGINE_LOCALES_PATH="${HERE}/usr/translations/qtwebengine_locales"
export QT_QUICK_CONTROLS_STYLE="Fusion"
exec "${HERE}/usr/bin/openorbital" "$@"
APPRUN
        chmod +x "${APPDIR}/AppRun"

        ARCH=x86_64 /tools/appimagetool \
            "${APPDIR}" \
            "/out/openorbital-${VERSION}-x86_64.AppImage"
        ls -lh "/out/openorbital-${VERSION}-x86_64.AppImage"
    '

