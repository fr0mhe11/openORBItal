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

if(ANDROID OR APPLE)
    find_package(KF6IconThemes QUIET)
    if(TARGET KF6::IconThemes)
        target_link_libraries(openorbital PRIVATE KF6::IconThemes)
        target_compile_definitions(openorbital PRIVATE OPENORBITAL_HAS_KICONTHEMES=1)
    endif()
endif()

if(ANDROID)
    find_package(ECM QUIET NO_MODULE)
    if(ECM_FOUND)
        list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
        include(KDEInstallDirs)
        include(ECMAddAndroidApk)
    endif()

    set_target_properties(openorbital PROPERTIES
        QT_ANDROID_PACKAGE_NAME "io.github.openorbital"
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
        QT_ANDROID_MIN_SDK_VERSION 28
        QT_ANDROID_TARGET_SDK_VERSION 34
        QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
        QT_ANDROID_VERSION_CODE 400
    )

    # libKirigamiPlatform.so is linked against the NDK's OpenMP runtime (libomp.so),
    # which Android does not provide at runtime -> bundle it into the APK.
    file(GLOB _oo_libomp
        "${CMAKE_ANDROID_NDK}/toolchains/llvm/prebuilt/*/lib/clang/*/lib/linux/aarch64/libomp.so")
    if(_oo_libomp)
        list(GET _oo_libomp 0 _oo_libomp)
        message(STATUS "Bundling OpenMP runtime: ${_oo_libomp}")
        set_property(TARGET openorbital APPEND PROPERTY QT_ANDROID_EXTRA_LIBS "${_oo_libomp}")
    endif()

    # Optional OpenSSL 3 runtime override when building outside KDE Craft.
    set(OPENORBITAL_ANDROID_OPENSSL_DIR "" CACHE PATH "android_openssl/ssl_3/arm64-v8a directory")
    if(OPENORBITAL_ANDROID_OPENSSL_DIR
       AND EXISTS "${OPENORBITAL_ANDROID_OPENSSL_DIR}/libssl_3.so"
       AND EXISTS "${OPENORBITAL_ANDROID_OPENSSL_DIR}/libcrypto_3.so")
        set_property(TARGET openorbital APPEND PROPERTY QT_ANDROID_EXTRA_LIBS
            "${OPENORBITAL_ANDROID_OPENSSL_DIR}/libssl_3.so"
            "${OPENORBITAL_ANDROID_OPENSSL_DIR}/libcrypto_3.so")
    endif()

    include(GNUInstallDirs)
    install(TARGETS openorbital
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )

    if(COMMAND kirigami_package_breeze_icons)
        kirigami_package_breeze_icons(ICONS
            list-add list-remove
            dialog-ok dialog-cancel
            application-menu overflow-menu
            go-previous go-next go-up go-down
            arrow-up arrow-down arrow-left arrow-right
            edit-clear edit-delete view-refresh
            checkmark visibility hint password-show-on password-show-off
            document-open folder
        )
    endif()

    # Package the full Breeze icon theme as a compressed binary Qt resource
    # (assets:/share/breeze-icons.rcc -> mounted at :/icons/breeze) so no
    # Kirigami / Breeze control icon is ever missing on Android.
    set(_oo_breeze_icons_dir "${CMAKE_BINARY_DIR}/breeze-icons/src/breeze-icons/icons")
    if(EXISTS "${_oo_breeze_icons_dir}" AND TARGET Qt6::rcc)
        find_package(Python3 COMPONENTS Interpreter REQUIRED)
        set(_oo_breeze_rcc "${CMAKE_BINARY_DIR}/breeze-icons.rcc")
        add_custom_command(
            OUTPUT "${_oo_breeze_rcc}"
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/packaging/build-breeze-rcc.py"
                --icons-dir "${_oo_breeze_icons_dir}"
                --rcc "$<TARGET_FILE:Qt6::rcc>"
                --output "${_oo_breeze_rcc}"
                --work-dir "${CMAKE_BINARY_DIR}/breeze-rcc-work"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/build-breeze-rcc.py"
            COMMENT "Building full Breeze icon theme resource (breeze-icons.rcc)"
            VERBATIM
        )
        add_custom_target(openorbital_breeze_rcc ALL DEPENDS "${_oo_breeze_rcc}")
        add_dependencies(openorbital openorbital_breeze_rcc)
        install(FILES "${_oo_breeze_rcc}" DESTINATION "${CMAKE_INSTALL_DATADIR}")
    endif()

    if(COMMAND ecm_add_android_apk)
        # Skip ECM's F-Droid fastlane metadata scan (which expects legacy manifest package="...").
        if(NOT TARGET create-apk)
            add_custom_target(create-apk)
        endif()
        if(NOT TARGET create-fastlane)
            add_custom_target(create-fastlane)
        endif()
        ecm_add_android_apk(openorbital ANDROID_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android")
    endif()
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

