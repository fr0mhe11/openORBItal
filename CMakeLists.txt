cmake_minimum_required(VERSION 3.22)

project(openorbital
    VERSION 0.4.0
    DESCRIPTION "Cross-platform Qt 6 / Kirigami manager for your own orbi.kr posts"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(BUILD_TESTING "Build automated QtTest unit tests" ON)

set(QT_REQUIRED_COMPONENTS
    Core
    Gui
    Network
    Qml
    Quick
    QuickControls2
    Svg
)
if(NOT ANDROID)
    list(APPEND QT_REQUIRED_COMPONENTS Widgets)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS ${QT_REQUIRED_COMPONENTS})
if(NOT ANDROID)
    find_package(Qt6 6.5 QUIET COMPONENTS WebEngineWidgets)
endif()
find_package(KF6Kirigami REQUIRED)

qt_standard_project_setup(REQUIRES 6.5)
if(COMMAND qt_policy)
    qt_policy(SET QTP0004 NEW)
endif()

# ---- Core & App static library (shared by app binary and unit tests) ----
add_library(openorbital_core STATIC
    src/core/Config.h
    src/core/Models.h
    src/core/Selectors.h
    src/core/Selectors.cpp
    src/core/Pacer.h
    src/core/Pacer.cpp
    src/core/Cooldown.h
    src/core/Cooldown.cpp
    src/core/OrbiClient.h
    src/core/OrbiClient.cpp
    src/core/TimelineFetcher.h
    src/core/TimelineFetcher.cpp
    src/core/BatchDeleter.h
    src/core/BatchDeleter.cpp
    src/core/Exporter.h
    src/core/Exporter.cpp
    src/platform/PlatformHelper.h
    src/platform/PlatformHelper.cpp
    src/app/PostListModel.h
    src/app/PostListModel.cpp
    src/app/LockListModel.h
    src/app/LockListModel.cpp
    src/app/LogModel.h
    src/app/LogModel.cpp
    src/app/AppController.h
    src/app/AppController.cpp
    src/cli/CliRunner.h
    src/cli/CliRunner.cpp
)

target_include_directories(openorbital_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(openorbital_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Svg
)

if(NOT ANDROID)
    target_link_libraries(openorbital_core PUBLIC Qt6::Widgets)
    if(Qt6WebEngineWidgets_FOUND)
        target_sources(openorbital_core PRIVATE
            src/platform/WebLoginDialog.h
            src/platform/WebLoginDialog.cpp
        )
        target_link_libraries(openorbital_core PUBLIC Qt6::WebEngineWidgets)
        target_compile_definitions(openorbital_core PUBLIC OPENORBITAL_HAS_WEBENGINE=1)
        message(STATUS "Desktop social/web login enabled (Qt6::WebEngineWidgets)")
    else()
        message(STATUS "Qt6::WebEngineWidgets not found; desktop social/web login disabled (install cmake(Qt6WebEngineWidgets) to enable)")
    endif()
endif()

if(TARGET KF6::Kirigami)
    target_link_libraries(openorbital_core PUBLIC KF6::Kirigami)
elseif(TARGET KF6::KirigamiPlatform)
    target_link_libraries(openorbital_core PUBLIC KF6::KirigamiPlatform)
endif()

# ---- Main Executable ----
qt_add_executable(openorbital
    src/main.cpp
)

set(ORBI_QML_FILES
    src/qml/Main.qml
    src/qml/LoginPage.qml
    src/qml/PostsPage.qml
    src/qml/ConfirmDeleteDialog.qml
    src/qml/LockManagerDialog.qml
    src/qml/LogDrawer.qml
)
foreach(_qml ${ORBI_QML_FILES})
    get_filename_component(_qml_name "${_qml}" NAME)
    set_source_files_properties("${_qml}" PROPERTIES QT_RESOURCE_ALIAS "${_qml_name}")
endforeach()

qt_add_qml_module(openorbital
    URI io.github.openorbital
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    QML_FILES ${ORBI_QML_FILES}
    RESOURCES
        resources/logo.png
        resources/icons/eye-symbolic.svg
        resources/icons/trash-symbolic.svg
        resources/icons/download-symbolic.svg
        resources/icons/refresh-symbolic.svg
        resources/icons/check-all-symbolic.svg
        resources/icons/copy-symbolic.svg
        resources/icons/stop-symbolic.svg
        resources/icons/log-symbolic.svg
        resources/icons/folder-symbolic.svg
        resources/icons/login-symbolic.svg
        resources/icons/close-symbolic.svg
        resources/icons/lock-symbolic.svg
        resources/icons/unlock-symbolic.svg
        resources/icons/menu-symbolic.svg
)

target_link_libraries(openorbital PRIVATE openorbital_core)

set_target_properties(openorbital PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "openORBItal"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.openorbital"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
)

if(ANDROID)
    set_target_properties(openorbital PROPERTIES
        QT_ANDROID_PACKAGE_NAME "io.github.openorbital"
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_MIN_SDK_VERSION 26
        QT_ANDROID_TARGET_SDK_VERSION 34
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE 400
    )

    # libKirigamiPlatform.so is linked against the NDK's OpenMP runtime (libomp.so),
    # which Android does not provide at runtime -> bundle it into the APK.
    file(GLOB _oo_libomp
        "${CMAKE_ANDROID_NDK}/toolchains/llvm/prebuilt/*/lib/clang/*/lib/linux/aarch64/libomp.so")
    if(NOT _oo_libomp)
        message(FATAL_ERROR "NDK libomp.so (aarch64) not found under ${CMAKE_ANDROID_NDK}")
    endif()
    list(GET _oo_libomp 0 _oo_libomp)
    message(STATUS "Bundling OpenMP runtime: ${_oo_libomp}")
    set_property(TARGET openorbital APPEND PROPERTY QT_ANDROID_EXTRA_LIBS "${_oo_libomp}")

    # Qt's TLS backend dlopen()s libssl_3.so / libcrypto_3.so at runtime; Android ships
    # none, so without them every HTTPS request fails. Bundle KDAB android_openssl.
    set(OPENORBITAL_ANDROID_OPENSSL_DIR "" CACHE PATH "android_openssl/ssl_3/arm64-v8a directory")
    if(NOT EXISTS "${OPENORBITAL_ANDROID_OPENSSL_DIR}/libssl_3.so"
       OR NOT EXISTS "${OPENORBITAL_ANDROID_OPENSSL_DIR}/libcrypto_3.so")
        message(FATAL_ERROR "Set OPENORBITAL_ANDROID_OPENSSL_DIR to KDAB android_openssl ssl_3/arm64-v8a")
    endif()
    set_property(TARGET openorbital APPEND PROPERTY QT_ANDROID_EXTRA_LIBS
        "${OPENORBITAL_ANDROID_OPENSSL_DIR}/libssl_3.so"
        "${OPENORBITAL_ANDROID_OPENSSL_DIR}/libcrypto_3.so")
elseif(NOT APPLE)
    include(GNUInstallDirs)
    install(TARGETS openorbital
        BUNDLE DESTINATION .
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
    install(FILES packaging/openorbital.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    install(FILES resources/logo.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
        RENAME openorbital.png
    )
    install(FILES LICENSE
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/openorbital
    )
endif()

# ---- Unit Tests ----
if(BUILD_TESTING AND NOT ANDROID)
    enable_testing()
    add_subdirectory(tests)
endif()

