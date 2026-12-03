# 3.25 for the LINUX variable
cmake_minimum_required(VERSION 3.25)

# on windows, pass the path to Qt, e.g. -DQt6_ROOT=C:/Qt/6.10.1/msvc2022_64

# the oldest MacOS Justly runs on, which Info.plist tells MacOS. Homebrew's
# libraries, which Justly bundles, are built for the MacOS they're installed
# on or older, so this is the MacOS Justly is built on, unless set with
# -DCMAKE_OSX_DEPLOYMENT_TARGET. Must be set before project()
if (CMAKE_HOST_APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    # on MacOS, sw_vers -productVersion, e.g. 26.7.2
    cmake_host_system_information(RESULT macos_version QUERY OS_RELEASE)
    if (NOT macos_version MATCHES "^[0-9]+")
        message(FATAL_ERROR "Couldn't read the MacOS version: ${macos_version}")
    endif()
    # e.g. 26.7
    string(REGEX MATCH "^[0-9]+\\.[0-9]+" macos_version "${macos_version}.0")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "${macos_version}")
endif()

project(Justly VERSION 1.2.0 LANGUAGES CXX)

# MuseScore's MS Basic soundfont, too big to commit to git, so users put it
# in the share folder (its license, licenses/MS_Basic.md, is committed)
set(soundfont_url "https://github.com/musescore/MuseScore/raw/v4.7.4/share/sound/MS%20Basic.sf3")
set(soundfont_file "${Justly_SOURCE_DIR}/share/MS_Basic.sf3")
if (NOT EXISTS "${soundfont_file}")
    message(FATAL_ERROR "Download ${soundfont_url} to ${soundfont_file}")
endif()
file(SHA256 "${soundfont_file}" soundfont_hash)
if (NOT soundfont_hash STREQUAL "5ea2375e8bd7d8e71def1036978c1621e85b66934169b6a2744b27b9b3c2d99c")
    message(FATAL_ERROR "${soundfont_file} isn't ${soundfont_url}")
endif()

# on Linux, the package manager (or Flatpak) provides Qt and FluidSynth, so
# Justly bundles neither, and its share folder goes in share/Justly alongside
# other apps'. On MacOS and Windows, Justly bundles them
if (APPLE)
    set(share_sub_folder "Resources")
elseif (LINUX)
    set(share_sub_folder "share/Justly")
else()
    set(share_sub_folder "share")
endif()

include(InstallRequiredSystemLibraries)

option(BUILD_TESTS "Build tests" OFF)
option(NO_REALTIME_AUDIO "Do not start realtime audio" OFF)
option(INCLUDE_WHAT_YOU_USE "Run include-what-you-use" OFF)
option(TRACK_COVERAGE "Track coverage" OFF)

find_package(FluidSynth REQUIRED)
find_package(LibXml2 REQUIRED)
# reads compressed .mxl scores
find_package(ZLIB REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Svg Widgets)

qt_standard_project_setup()

if (INCLUDE_WHAT_YOU_USE)
    # headers without matching .cpp files won't get checked by default
    # so specify all header dirs (iwyu's * also matches across /)
    set(CMAKE_CXX_INCLUDE_WHAT_YOU_USE
        include-what-you-use
        -Xiwyu --mapping_file=${Justly_SOURCE_DIR}/map.imp
        -Xiwyu --check_also=${Justly_SOURCE_DIR}/library/*
        -Xiwyu --check_also=${Justly_SOURCE_DIR}/executable/*
        -Xiwyu --check_also=${Justly_SOURCE_DIR}/tests/*
    )
endif()

if (MSVC)
    add_compile_options("/W4")
else()
    add_compile_options("-Wall" "-Wextra" "-Wpedantic"
        "$<$<OR:$<CONFIG:Debug>,$<BOOL:${TRACK_COVERAGE}>>:-Og>"
    )
endif()

# fails the build if a library it links needs a newer MacOS than
# CMAKE_OSX_DEPLOYMENT_TARGET, which the linker otherwise only warns about,
# since then Justly won't open on the MacOS it says it supports. This makes
# every linker warning an error
if (APPLE)
    add_link_options("LINKER:-fatal_warnings")
endif()

if (TRACK_COVERAGE)
    add_compile_options("--coverage")
    add_link_options("--coverage")
endif()

# add an extra subfolder so that we can put a share folder next to it
# to mirror the install tree
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

qt_add_library(JustlyLibrary STATIC)
qt_add_executable(Justly)

add_subdirectory("library")
add_subdirectory("executable")

if (APPLE)
    set(justly_contents_folder "Justly.app/Contents/")
else()
    set(justly_contents_folder "")
endif()

# need to call before the deploy script
install(TARGETS Justly
    RUNTIME DESTINATION bin
    BUNDLE DESTINATION .
)

# install the share folder, and also put it into the build dir so Justly works there too
install(DIRECTORY "${Justly_SOURCE_DIR}/share/"
    DESTINATION "${justly_contents_folder}${share_sub_folder}")
# next to the third-party licenses in share/licenses
install(FILES "${Justly_SOURCE_DIR}/LICENSE.md"
    DESTINATION "${justly_contents_folder}${share_sub_folder}/licenses"
    RENAME "Justly.md"
)
add_custom_command(TARGET Justly POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${Justly_SOURCE_DIR}/share/" "$<TARGET_FILE_DIR:Justly>/../${share_sub_folder}"
)

# the test executables install next to Justly, inside its bundle on MacOS
# (see tests/CMakeLists.txt), so they have to exist before the deploy script
set(test_targets "")
if (BUILD_TESTS)
    # has to be in the top-level directory so ctest finds the tests there
    enable_testing()
    add_subdirectory("tests")
endif()

# on Linux, the installed targets use the system's libraries where they
# are, so there's nothing to deploy
if (NOT LINUX)
    # like qt_generate_deploy_app_script, but also deploys what the test
    # executables need (e.g. QtTest), and fixes them up to use what's
    # bundled. Paths are relative to the install prefix on MacOS; on Windows,
    # windeployqt reads the build tree's executables and copies to bin
    set(deploy_executables "")
    foreach(test_target ${test_targets})
        if (APPLE)
            list(APPEND deploy_executables
                "\"${test_runtime_folder}/$<TARGET_FILE_NAME:${test_target}>\"")
        else()
            list(APPEND deploy_executables "\"$<TARGET_FILE:${test_target}>\"")
        endif()
    endforeach()
    list(JOIN deploy_executables " " deploy_executables)
    if (deploy_executables)
        set(additional_executables "ADDITIONAL_EXECUTABLES ${deploy_executables}")
    else()
        set(additional_executables "")
    endif()

    if (APPLE)
        set(deploy_executable "\"$<TARGET_FILE_NAME:Justly>.app\"")
        set(generate_qt_conf "")
    else()
        set(deploy_executable "\"$<TARGET_FILE:Justly>\"")
        set(generate_qt_conf "GENERATE_QT_CONF")
    endif()

    qt_generate_deploy_script(
        TARGET Justly
        OUTPUT_SCRIPT deploy_script
        CONTENT "
qt_deploy_runtime_dependencies(
    EXECUTABLE ${deploy_executable}
    ${additional_executables}
    ${generate_qt_conf}
    NO_TRANSLATIONS
)
")
    install(SCRIPT ${deploy_script})
endif()

if (LINUX)
    add_subdirectory("linux")
elseif (WIN32)
    add_subdirectory("windows")
endif()

# after deploying, see tests/CMakeLists.txt
if (BUILD_TESTS)
    justly_install_offscreen_plugin()
endif()

include(CPack)