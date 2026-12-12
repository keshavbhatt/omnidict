cmake_minimum_required(VERSION 3.21)

project(omnidict
    VERSION 1.2.0
    DESCRIPTION "Offline dictionary with a catalog of downloadable dictionaries"
    HOMEPAGE_URL "https://github.com/keshavbhatt/omnidict"
    LANGUAGES CXX
)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
option(OMNIDICT_BUILD_TESTS "Build unit tests" ON)
option(OMNIDICT_WERROR "Treat warnings as errors" OFF)
option(OMNIDICT_ENABLE_CLANG_TIDY "Run clang-tidy during the build" OFF)
# Omnidict Pro through the Ktechpit licensing module (ADR-024): on for the Microsoft Store build.
if(WIN32)
    set(_omnidict_licensing_default ON)
else()
    set(_omnidict_licensing_default OFF)
endif()
option(OMNIDICT_LICENSING "Build Omnidict Pro with the Ktechpit licensing module" ${_omnidict_licensing_default})

# ---------------------------------------------------------------------------
# Global settings
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Build type" FORCE)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Warnings)
include(Version)

# ---------------------------------------------------------------------------
# Qt version. Linux builds and runs on 6.11, the version shipped by the
# kde-qt6-core24-sdk snap and the Flathub KDE runtime (ADR-009).
# Components are added in the milestone that first uses them.
# ---------------------------------------------------------------------------
set(OMNIDICT_QT_MIN_VERSION "6.11" CACHE STRING "Minimum required Qt6 version")
find_package(Qt6 ${OMNIDICT_QT_MIN_VERSION} REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Svg
    Network
    DBus
)
qt_standard_project_setup()

# Dictionary bundles are read with the SQLite C API (ADR-003); headword
# normalization uses ICU so it matches the pipeline (ADR-005); `.odict`
# bundles are zstd-compressed and decompressed on install (ADR-015).
find_package(SQLite3 REQUIRED)
find_package(ICU REQUIRED COMPONENTS uc)
find_package(Zstd REQUIRED)

include(SnapSdkWorkaround)

if(MSVC)
    add_compile_options(/utf-8 /bigobj)
endif()

# The look and the shared sheets (ADR-026): a squashed subtree of
# github.com/keshavbhatt/ktechpit-style, never edited here. Added before the definitions below,
# as it brings its own.
get_filename_component(OMNIDICT_STYLE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../libs/ktechpit-style" ABSOLUTE)
add_subdirectory("${OMNIDICT_STYLE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/ktechpit-style" EXCLUDE_FROM_ALL)

# Qt hygiene: forces explicit string conversions and keyword-free signal syntax.
add_compile_definitions(
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    QT_NO_CAST_FROM_BYTEARRAY
    QT_NO_KEYWORDS
    QT_NO_FOREACH
    QT_DISABLE_DEPRECATED_UP_TO=0x061100
    QT_USE_QSTRINGBUILDER
)

if(OMNIDICT_ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE NAMES clang-tidy)
    if(CLANG_TIDY_EXE)
        set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXE}")
    else()
        message(WARNING "clang-tidy requested but not found")
    endif()
endif()

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------
add_subdirectory(src)

# ---------------------------------------------------------------------------
# Desktop integration (Linux): hicolor icons, the .desktop file and the AppStream
# metainfo, which the snap and the Flatpak take from the install tree.
# ---------------------------------------------------------------------------
if(LINUX)
    include(GNUInstallDirs)
    install(DIRECTORY src/resources/icons/hicolor
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons)
    install(FILES dist/linux/com.ktechpit.omnidict.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES dist/linux/com.ktechpit.omnidict.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
endif()

if(OMNIDICT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
