#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

VERSION="$(sed -nE 's/^[[:space:]]*VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' CMakeLists.txt | head -n 1)"
PKG="openorbital"
BUILD_DIR="${ROOT_DIR}/build-rpm"
RPMTOP="${ROOT_DIR}/packaging/rpmbuild"
STAGE_DIR="${RPMTOP}/stage/${PKG}-${VERSION}"
DIST_DIR="${ROOT_DIR}/dist_pkgs"

mkdir -p "${DIST_DIR}"

echo "==> Building Release binary for RPM (${VERSION})"
cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DBUILD_TESTING=OFF
cmake --build "${BUILD_DIR}"

echo "==> Staging RPM payload"
rm -rf "${RPMTOP}"
mkdir -p "${RPMTOP}"/{BUILD,RPMS,SOURCES,SPECS,SRPMS,BUILDROOT}
mkdir -p "${STAGE_DIR}"
DESTDIR="${STAGE_DIR}" cmake --install "${BUILD_DIR}"

# Generate 128x128 and 256x256 hicolor icons alongside 512x512
mkdir -p \
    "${STAGE_DIR}/usr/share/icons/hicolor/128x128/apps" \
    "${STAGE_DIR}/usr/share/icons/hicolor/256x256/apps"
if command -v magick >/dev/null 2>&1; then
    magick "${ROOT_DIR}/resources/logo.png" -alpha on -filter Lanczos -resize 128x128 -strip "PNG32:${STAGE_DIR}/usr/share/icons/hicolor/128x128/apps/${PKG}.png"
    magick "${ROOT_DIR}/resources/logo.png" -alpha on -filter Lanczos -resize 256x256 -strip "PNG32:${STAGE_DIR}/usr/share/icons/hicolor/256x256/apps/${PKG}.png"
else
    cp "${ROOT_DIR}/resources/logo.png" "${STAGE_DIR}/usr/share/icons/hicolor/128x128/apps/${PKG}.png"
    cp "${ROOT_DIR}/resources/logo.png" "${STAGE_DIR}/usr/share/icons/hicolor/256x256/apps/${PKG}.png"
fi

tar czf "${RPMTOP}/SOURCES/${PKG}-${VERSION}.tar.gz" -C "${RPMTOP}/stage" "${PKG}-${VERSION}"
sed "s/^Version:.*/Version:        ${VERSION}/" "${ROOT_DIR}/packaging/rpm/${PKG}.spec" \
    > "${RPMTOP}/SPECS/${PKG}.spec"

echo "==> Running rpmbuild"
rpmbuild --define "_topdir ${RPMTOP}" --define "_tmppath /tmp" -bb "${RPMTOP}/SPECS/${PKG}.spec"

cp "${RPMTOP}"/RPMS/x86_64/*.rpm "${DIST_DIR}/"
echo "==> RPM built:"
ls -lh "${DIST_DIR}"/*.rpm

