#!/usr/bin/env bash
set -euo pipefail

# Builds an arm64-v8a Android APK using KDE's official Qt 6.11 Android CI container
# (via podman or docker). Caches the Qt 6.11.2 android_arm64_v8a SDK and cross-compiled
# KF6Kirigami inside build-android/ so subsequent builds are fast.

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/build-android"
DIST_DIR="${ROOT_DIR}/dist_pkgs"
IMAGE="${KDE_ANDROID_IMAGE:-invent-registry.kde.org/sysadmin/ci-images/android-qt611:latest}"
QT_VER="${QT_ANDROID_VERSION:-6.11.2}"
KF6_VER="${KF6_ANDROID_VERSION:-6.32.0}"
PLASMA_VER="${PLASMA_ANDROID_VERSION:-6.8.3}"
VERSION="$(sed -nE 's/^[[:space:]]*VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "${ROOT_DIR}/CMakeLists.txt" | head -n 1)"

if command -v podman >/dev/null 2>&1; then
    RUNTIME="podman"
    EXTRA_RUN_ARGS=(--userns=keep-id)
elif command -v docker >/dev/null 2>&1; then
    RUNTIME="docker"
    EXTRA_RUN_ARGS=()
else
    echo "Error: podman or docker is required for containerized Android APK builds." >&2
    echo "Install podman on openSUSE with: sudo zypper install podman" >&2
    exit 1
fi

mkdir -p "${OUT_DIR}" "${DIST_DIR}"

# OpenSSL 3 runtime for Qt's TLS backend (Android ships none).
if [ ! -f "${OUT_DIR}/android_openssl/ssl_3/arm64-v8a/libssl_3.so" ]; then
    git clone --depth 1 https://github.com/KDAB/android_openssl.git "${OUT_DIR}/android_openssl"
fi

echo "==> Building Android arm64-v8a APK (${VERSION}) using ${RUNTIME} (${IMAGE})"
"${RUNTIME}" run --rm \
    "${EXTRA_RUN_ARGS[@]}" \
    -v "${ROOT_DIR}:/src:z,ro" \
    -v "${OUT_DIR}:/build:z" \
    -e "QT_VER=${QT_VER}" \
    -e "KF6_VER=${KF6_VER}" \
    -e "PLASMA_VER=${PLASMA_VER}" \
    -w /build \
    "${IMAGE}" \
    bash -lc '
        set -euo pipefail
        QT_ANDROID_PREFIX="/build/qt-sdk/${QT_VER}/android_arm64_v8a"
        KF6_PREFIX="/build/kf6-android"
        KF6_MAJOR_MINOR="${KF6_VER%.*}"

        # 1. Install Qt Android arm64_v8a SDK once into /build/qt-sdk
        if [ ! -x "${QT_ANDROID_PREFIX}/bin/qt-cmake" ]; then
            echo "==> Installing Qt ${QT_VER} android_arm64_v8a via aqtinstall"
            python3 -m venv /tmp/aqt
            /tmp/aqt/bin/pip install -q aqtinstall
            /tmp/aqt/bin/aqt install-qt all_os android "${QT_VER}" android_arm64_v8a -O /build/qt-sdk -m qtshadertools
        fi

        # 2. Cross-compile extra-cmake-modules and KF6Kirigami once into /build/kf6-android
        if [ ! -f "${KF6_PREFIX}/lib/cmake/KF6Kirigami/KF6KirigamiConfig.cmake" ]; then
            echo "==> Building extra-cmake-modules & KF6Kirigami ${KF6_VER} for android_arm64_v8a"
            mkdir -p /tmp/kf6-src "${KF6_PREFIX}"
            cd /tmp/kf6-src

            curl -fL -o ecm.tar.xz "https://download.kde.org/stable/frameworks/${KF6_MAJOR_MINOR}/extra-cmake-modules-${KF6_VER}.tar.xz"
            tar xf ecm.tar.xz
            cmake -S "extra-cmake-modules-${KF6_VER}" -B /tmp/build-ecm -G Ninja \
                -DCMAKE_INSTALL_PREFIX="${KF6_PREFIX}" \
                -DBUILD_TESTING=OFF \
                -DBUILD_HTML_DOCS=OFF \
                -DBUILD_MAN_DOCS=OFF \
                -DBUILD_QTHELP_DOCS=OFF
            cmake --build /tmp/build-ecm
            cmake --install /tmp/build-ecm

            curl -fL -o kirigami.tar.xz "https://download.kde.org/stable/frameworks/${KF6_MAJOR_MINOR}/kirigami-${KF6_VER}.tar.xz"
            tar xf kirigami.tar.xz
            "${QT_ANDROID_PREFIX}/bin/qt-cmake" -S "kirigami-${KF6_VER}" -B /tmp/build-kirigami -G Ninja \
                -DCMAKE_BUILD_TYPE=Release \
                -DCMAKE_INSTALL_PREFIX="${KF6_PREFIX}" \
                -DQT_HOST_PATH="${QT_HOST_PATH}" \
                -DANDROID_SDK_ROOT="${ANDROID_SDK_ROOT}" \
                -DANDROID_NDK_ROOT="${ANDROID_NDK_ROOT}" \
                -DANDROID_ABI=arm64-v8a \
                -DCMAKE_FIND_ROOT_PATH="${QT_ANDROID_PREFIX};${KF6_PREFIX}" \
                -DBUILD_TESTING=OFF \
                -DBUILD_EXAMPLES=OFF \
                -DBUILD_QCH=OFF
            cmake --build /tmp/build-kirigami
            cmake --install /tmp/build-kirigami
        fi

        # 2b. Cross-compile KF6Config, KF6GuiAddons, and qqc2-breeze-style (org.kde.breeze) once
        if [ ! -f "${KF6_PREFIX}/lib/qml/org/kde/breeze/qmldir" ]; then
            echo "==> Building KF6Config, KF6GuiAddons & qqc2-breeze-style ${PLASMA_VER} for android_arm64_v8a"
            mkdir -p /tmp/kf6-src "${KF6_PREFIX}"
            cd /tmp/kf6-src

            if [ ! -f "${KF6_PREFIX}/lib/cmake/KF6Config/KF6ConfigConfig.cmake" ]; then
                curl -fL -o kconfig.tar.xz "https://download.kde.org/stable/frameworks/${KF6_MAJOR_MINOR}/kconfig-${KF6_VER}.tar.xz"
                tar xf kconfig.tar.xz
                "${QT_ANDROID_PREFIX}/bin/qt-cmake" -S "kconfig-${KF6_VER}" -B /tmp/build-kconfig -G Ninja \
                    -DCMAKE_BUILD_TYPE=Release \
                    -DCMAKE_INSTALL_PREFIX="${KF6_PREFIX}" \
                    -DQT_HOST_PATH="${QT_HOST_PATH}" \
                    -DANDROID_SDK_ROOT="${ANDROID_SDK_ROOT}" \
                    -DANDROID_NDK_ROOT="${ANDROID_NDK_ROOT}" \
                    -DANDROID_ABI=arm64-v8a \
                    -DCMAKE_FIND_ROOT_PATH="${QT_ANDROID_PREFIX};${KF6_PREFIX}" \
                    -DKCONFIG_USE_DBUS=OFF \
                    -DKCONFIG_USE_GUI=ON \
                    -DKCONFIG_USE_QML=OFF \
                    -DBUILD_TESTING=OFF \
                    -DBUILD_QCH=OFF
                cmake --build /tmp/build-kconfig
                cmake --install /tmp/build-kconfig
            fi

            if [ ! -f "${KF6_PREFIX}/lib/cmake/KF6GuiAddons/KF6GuiAddonsConfig.cmake" ]; then
                curl -fL -o kguiaddons.tar.xz "https://download.kde.org/stable/frameworks/${KF6_MAJOR_MINOR}/kguiaddons-${KF6_VER}.tar.xz"
                tar xf kguiaddons.tar.xz
                sed -i -E "s/add_subdirectory\(android\)//g" "kguiaddons-${KF6_VER}/src/CMakeLists.txt"
                "${QT_ANDROID_PREFIX}/bin/qt-cmake" -S "kguiaddons-${KF6_VER}" -B /tmp/build-kguiaddons -G Ninja \
                    -DCMAKE_BUILD_TYPE=Release \
                    -DCMAKE_INSTALL_PREFIX="${KF6_PREFIX}" \
                    -DQT_HOST_PATH="${QT_HOST_PATH}" \
                    -DANDROID_SDK_ROOT="${ANDROID_SDK_ROOT}" \
                    -DANDROID_NDK_ROOT="${ANDROID_NDK_ROOT}" \
                    -DANDROID_ABI=arm64-v8a \
                    -DCMAKE_FIND_ROOT_PATH="${QT_ANDROID_PREFIX};${KF6_PREFIX}" \
                    -DWITH_WAYLAND=OFF \
                    -DWITH_X11=OFF \
                    -DBUILD_GEO_SCHEME_HANDLER=OFF \
                    -DBUILD_TESTING=OFF \
                    -DBUILD_QCH=OFF
                cmake --build /tmp/build-kguiaddons
                cmake --install /tmp/build-kguiaddons
            fi

            curl -fL -o qqc2-breeze-style.tar.xz "https://download.kde.org/stable/plasma/${PLASMA_VER}/qqc2-breeze-style-${PLASMA_VER}.tar.xz"
            tar xf qqc2-breeze-style.tar.xz
            # Build only the pure QML Breeze style (org.kde.breeze + org.kde.breeze.impl)
            # without desktop-only ColorScheme/IconThemes integration.
            sed -i -E \
                -e "s/ColorScheme IconThemes//g" \
                -e "s/add_subdirectory\(kirigami-plasmadesktop-integration\)//g" \
                -e "/install\(EXPORT QQC2BreezeStyleTargets/d" \
                "qqc2-breeze-style-${PLASMA_VER}/CMakeLists.txt"
            "${QT_ANDROID_PREFIX}/bin/qt-cmake" -S "qqc2-breeze-style-${PLASMA_VER}" -B /tmp/build-breeze -G Ninja \
                -DCMAKE_BUILD_TYPE=Release \
                -DCMAKE_INSTALL_PREFIX="${KF6_PREFIX}" \
                -DQT_HOST_PATH="${QT_HOST_PATH}" \
                -DANDROID_SDK_ROOT="${ANDROID_SDK_ROOT}" \
                -DANDROID_NDK_ROOT="${ANDROID_NDK_ROOT}" \
                -DANDROID_ABI=arm64-v8a \
                -DCMAKE_FIND_ROOT_PATH="${QT_ANDROID_PREFIX};${KF6_PREFIX}" \
                -DUSE_DBUS=OFF \
                -DBUILD_TESTING=OFF
            cmake --build /tmp/build-breeze
            cmake --install /tmp/build-breeze
        fi

        # androiddeployqt looks for <extraPrefixDir>/qml, while KF6 installs QML under lib/qml.
        ln -sfn lib/qml "${KF6_PREFIX}/qml"

        # 3. Build openORBItal APK
        echo "==> Configuring & building openORBItal APK"
        export GRADLE_USER_HOME="/build/.gradle"
        "${QT_ANDROID_PREFIX}/bin/qt-cmake" -S /src -B /build/app -G Ninja \
            -DCMAKE_BUILD_TYPE=Release \
            -DQT_HOST_PATH="${QT_HOST_PATH}" \
            -DANDROID_SDK_ROOT="${ANDROID_SDK_ROOT}" \
            -DANDROID_NDK_ROOT="${ANDROID_NDK_ROOT}" \
            -DANDROID_ABI=arm64-v8a \
            -DCMAKE_FIND_ROOT_PATH="${QT_ANDROID_PREFIX};${KF6_PREFIX}" \
            -DQT_ADDITIONAL_PACKAGES_PREFIX_PATH="${KF6_PREFIX}" \
            -DOPENORBITAL_ANDROID_OPENSSL_DIR=/build/android_openssl/ssl_3/arm64-v8a \
            -DBUILD_TESTING=OFF
        cmake --build /build/app --target apk

        # 4. Align and sign APK so Android devices can install it directly
        UNSIGNED_APK="$(find /build/app -name "*release-unsigned.apk" | head -n 1 || true)"
        if [ -z "${UNSIGNED_APK}" ]; then
            UNSIGNED_APK="$(find /build/app -name "*.apk" | head -n 1 || true)"
        fi
        BUILD_TOOLS="${ANDROID_SDK_ROOT}/build-tools/${ANDROID_BUILD_TOOLS_REVISION}"
        KEYSTORE="/build/openorbital-release.keystore"
        if [ ! -f "${KEYSTORE}" ]; then
            keytool -genkeypair -v \
                -keystore "${KEYSTORE}" \
                -storepass openorbital \
                -keypass openorbital \
                -alias openorbital \
                -keyalg RSA -keysize 2048 -validity 10000 \
                -dname "CN=openORBItal, O=openORBItal, C=KR"
        fi
        ALIGNED_APK="/build/app/openorbital-aligned.apk"
        SIGNED_APK="/build/app/openorbital-signed.apk"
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

APK_PATH="${OUT_DIR}/app/openorbital-signed.apk"
if [ -f "${APK_PATH}" ]; then
    cp "${APK_PATH}" "${DIST_DIR}/openorbital-${VERSION}-android-arm64.apk"
    echo "==> Signed APK copied to: ${DIST_DIR}/openorbital-${VERSION}-android-arm64.apk"
    ls -lh "${DIST_DIR}/openorbital-${VERSION}-android-arm64.apk"
else
    echo "Error: Signed APK was not produced at ${APK_PATH}" >&2
    exit 1
fi
