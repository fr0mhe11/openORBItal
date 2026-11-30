#!/usr/bin/env bash
set -euo pipefail

# Builds an authentic Debian/Ubuntu amd64 .deb inside a Debian Trixie container
# (which ships Qt 6 + KF6 Kirigami + Qt6WebEngineWidgets) via podman or docker.

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIST_DIR="${ROOT_DIR}/dist_pkgs"
IMAGE="${DEB_BUILD_IMAGE:-docker.io/library/debian:trixie}"
VERSION="$(sed -nE 's/^[[:space:]]*VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "${ROOT_DIR}/CMakeLists.txt" | head -n 1)"

if command -v podman >/dev/null 2>&1; then
    RUNTIME="podman"
elif command -v docker >/dev/null 2>&1; then
    RUNTIME="docker"
else
    echo "Error: podman or docker is required to build the .deb package." >&2
    exit 1
fi

mkdir -p "${DIST_DIR}"

echo "==> Building .deb (${VERSION}) using ${RUNTIME} (${IMAGE})"
"${RUNTIME}" run --rm \
    -v "${ROOT_DIR}:/src:z,ro" \
    -v "${DIST_DIR}:/out:z" \
    -e "VERSION=${VERSION}" \
    "${IMAGE}" \
    bash -lc '
        set -euo pipefail
        export DEBIAN_FRONTEND=noninteractive
        apt-get update
        apt-get install -y --no-install-recommends \
            ca-certificates cmake ninja-build g++ pkg-config dpkg-dev imagemagick \
            qt6-base-dev qt6-declarative-dev qt6-svg-dev qt6-webengine-dev \
            extra-cmake-modules libkirigami-dev \
            qml6-module-org-kde-kirigami qml6-module-qtquick-controls \
            qml6-module-qtquick-dialogs qml6-module-qtquick-layouts

        cmake -S /src -B /tmp/build-deb -G Ninja \
            -DCMAKE_BUILD_TYPE=Release \
            -DCMAKE_INSTALL_PREFIX=/usr \
            -DBUILD_TESTING=OFF
        cmake --build /tmp/build-deb

        DEBROOT=/tmp/debroot
        rm -rf "${DEBROOT}"
        mkdir -p "${DEBROOT}/DEBIAN"
        DESTDIR="${DEBROOT}" cmake --install /tmp/build-deb

        mkdir -p \
            "${DEBROOT}/usr/share/icons/hicolor/128x128/apps" \
            "${DEBROOT}/usr/share/icons/hicolor/256x256/apps" \
            "${DEBROOT}/usr/share/doc/openorbital"
        convert /src/resources/logo.png -alpha on -filter Lanczos -resize 128x128 -strip "PNG32:${DEBROOT}/usr/share/icons/hicolor/128x128/apps/openorbital.png"
        convert /src/resources/logo.png -alpha on -filter Lanczos -resize 256x256 -strip "PNG32:${DEBROOT}/usr/share/icons/hicolor/256x256/apps/openorbital.png"
        install -Dm0644 /src/LICENSE "${DEBROOT}/usr/share/doc/openorbital/copyright"

        # Compute exact shared library dependencies via dpkg-shlibdeps
        mkdir -p /tmp/shlibwork/debian
        cat > /tmp/shlibwork/debian/control << CTRL
Source: openorbital
Section: utils
Priority: optional
Maintainer: openORBItal <noreply@github.com>

Package: openorbital
Architecture: amd64
CTRL
        SHLIBS="$(cd /tmp/shlibwork && dpkg-shlibdeps -O "${DEBROOT}/usr/bin/openorbital" | sed "s/^shlibs:Depends=//")"
        INSTALLED_SIZE="$(du -sk "${DEBROOT}/usr" | cut -f1)"

        cat > "${DEBROOT}/DEBIAN/control" << EOF
Package: openorbital
Version: ${VERSION}
Section: utils
Priority: optional
Architecture: amd64
Installed-Size: ${INSTALLED_SIZE}
Depends: ${SHLIBS}, qml6-module-org-kde-kirigami, qml6-module-qtquick-controls, qml6-module-qtquick-dialogs, qml6-module-qtquick-layouts, qt6-svg-plugins
Maintainer: openORBItal <noreply@github.com>
Homepage: https://github.com/fr0mhe11/openORBItal
Description: Cross-platform Qt 6 / Kirigami manager for your own orbi.kr posts
 View, back up (JSON/CSV), lock, or safely delete your own orbi.kr posts through
 a native Qt 6 / Kirigami GUI with optional embedded browser social login.
EOF
        chmod 0644 "${DEBROOT}/DEBIAN/control"

        dpkg-deb --build --root-owner-group "${DEBROOT}" "/out/openorbital_${VERSION}_amd64.deb"
        ls -lh "/out/openorbital_${VERSION}_amd64.deb"
    '

