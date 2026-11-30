#!/usr/bin/env bash
set -euo pipefail

# Builds an arm64-v8a Android APK using KDE's official Craft (CraftMaster) +
# Qt 6.11 Android CI container. Craft pulls prebuilt binary caches for Qt 6,
# OpenSSL 3, KF6Kirigami, KIconThemes, KColorScheme, breeze-icons, and
# qqc2-breeze-style (including kirigami-plasmadesktop-integration).

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CRAFT_DIR="${ROOT_DIR}/build-craft"
KEY_DIR="${ROOT_DIR}/build-android"
DIST_DIR="${ROOT_DIR}/dist_pkgs"
IMAGE="${KDE_ANDROID_IMAGE:-invent-registry.kde.org/sysadmin/ci-images/android-qt611:latest}"
CRAFT_TARGET="${KDECI_CRAFT_PLATFORM:-android-arm64-clang}"
VERSION="$(sed -nE 's/^[[:space:]]*VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "${ROOT_DIR}/CMakeLists.txt" | head -n 1)"

if command -v podman >/dev/null 2>&1; then
    RUNTIME="podman"
    EXTRA_RUN_ARGS=(--userns=keep-id)
elif command -v docker >/dev/null 2>&1; then
    RUNTIME="docker"
    EXTRA_RUN_ARGS=()
else
    echo "Error: podman or docker is required for containerized Android APK builds." >&2
    exit 1
fi

mkdir -p "${CRAFT_DIR}" "${KEY_DIR}" "${DIST_DIR}"

echo "==> Building Android ${CRAFT_TARGET} APK (${VERSION}) via KDE Craft using ${RUNTIME} (${IMAGE})"
"${RUNTIME}" run --rm \
    "${EXTRA_RUN_ARGS[@]}" \
    -v "${ROOT_DIR}:/src:z,ro" \
    -v "${CRAFT_DIR}:/craft:z" \
    -v "${KEY_DIR}:/keys:z" \
    -e "CRAFT_TARGET=${CRAFT_TARGET}" \
    -w /craft \
    "${IMAGE}" \
    bash -lc '
        set -euo pipefail

        if [ ! -d /craft/craftmaster/.git ]; then
            echo "==> Cloning KDE CraftMaster"
            git clone --depth 1 https://invent.kde.org/packaging/craftmaster.git /craft/craftmaster
        fi
        if [ ! -d /craft/craft-ci/.git ]; then
            echo "==> Cloning KDE craft-ci config"
            git clone --depth 1 https://invent.kde.org/sysadmin/craft-ci.git /craft/craft-ci
        fi

        craftmaster() {
            python3 /craft/craftmaster/CraftMaster.py \
                --config /craft/craft-ci/qt6/CraftConfig.ini \
                --config-override /src/packaging/craft/CraftOverride.ini \
                --target "${CRAFT_TARGET}" \
                "$@"
        }

        echo "==> Setting up KDE Craft (${CRAFT_TARGET})"
        craftmaster --setup
        craftmaster -c -i craft

        echo "==> Installing prebuilt KDE/Qt6 Android dependencies via Craft"
        craftmaster -c --install-deps openorbital

        echo "==> Building openORBItal via Craft"
        craftmaster -c -i --no-cache --options openorbital.srcDir=/src openorbital

        echo "==> Packaging openORBItal APK via Craft"
        craftmaster -c --package --options openorbital.srcDir=/src openorbital

        PKG_DIR="$(craftmaster -c -q --get "packageDestinationDir()" virtual/base | tail -n 1)"
        echo "==> Craft package dir: ${PKG_DIR}"
        ls -lh "${PKG_DIR}"

        UNSIGNED_APK="$(find "${PKG_DIR}" -maxdepth 2 -name "*.apk" | head -n 1 || true)"
        if [ -z "${UNSIGNED_APK}" ]; then
            echo "Error: Craft did not produce an APK under ${PKG_DIR}" >&2
            exit 1
        fi

        BUILD_TOOLS="${ANDROID_SDK_ROOT}/build-tools/${ANDROID_BUILD_TOOLS_REVISION}"
        KEYSTORE="/keys/openorbital-release.keystore"
        if [ ! -f "${KEYSTORE}" ]; then
            keytool -genkeypair -v \
                -keystore "${KEYSTORE}" \
                -storepass openorbital \
                -keypass openorbital \
                -alias openorbital \
                -keyalg RSA -keysize 2048 -validity 10000 \
                -dname "CN=openORBItal, O=openORBItal, C=KR"
        fi

        ALIGNED_APK="/craft/openorbital-aligned.apk"
        SIGNED_APK="/craft/openorbital-signed.apk"
        rm -f "${ALIGNED_APK}" "${SIGNED_APK}"
        "${BUILD_TOOLS}/zipalign" -p -f 4 "${UNSIGNED_APK}" "${ALIGNED_APK}"
        "${BUILD_TOOLS}/apksigner" sign \
            --ks "${KEYSTORE}" \
            --ks-pass pass:openorbital \
            --key-pass pass:openorbital \
            --ks-key-alias openorbital \
            --out "${SIGNED_APK}" \
            "${ALIGNED_APK}"
        "${BUILD_TOOLS}/apksigner" verify "${SIGNED_APK}"
        ls -lh "${SIGNED_APK}"
    '

APK_PATH="${CRAFT_DIR}/openorbital-signed.apk"
if [ -f "${APK_PATH}" ]; then
    cp "${APK_PATH}" "${DIST_DIR}/openorbital-${VERSION}-android-arm64.apk"
    echo "==> Signed Craft APK copied to: ${DIST_DIR}/openorbital-${VERSION}-android-arm64.apk"
    ls -lh "${DIST_DIR}/openorbital-${VERSION}-android-arm64.apk"
else
    echo "Error: Signed APK not found at ${APK_PATH}" >&2
    exit 1
fi
