find_package(Qt6 REQUIRED COMPONENTS Test)
# reads exported audio back in. vcpkg and Homebrew provide a CMake
# config, but Linux distributions usually only ship a pkg-config file
find_package(SndFile CONFIG QUIET)
if (SndFile_FOUND)
    set(sndfile_target SndFile::sndfile)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(sndfile REQUIRED IMPORTED_TARGET sndfile)
    set(sndfile_target PkgConfig::sndfile)
endif()

# one executable per suite, the way QtTest expects: <Suite>/<Suite>.hpp
# declares the suite's QObject test class, and <Suite>/<Suite>.cpp defines it
# and has its own QTEST_MAIN. CTest runs them all
set(test_targets
    ArrangementTests
    CellTypeTests
    ExportTests
    IOTests
    MeasureOrderTests
    MusicXMLTests
    PasteTests
    PianoRollTests
    PlaybackTests
    SaveRecoveryTests
    TableTests
    TimelineTests
    VoiceTests
    VoiceViewTests
)

add_subdirectory("fixture")

# put the share folders next to the test executables in the build tree too,
# so they can run from there. Once for all suites, not once per executable,
# because the soundfont is big
file(GLOB_RECURSE test_share_files CONFIGURE_DEPENDS
    "${Justly_SOURCE_DIR}/share/*"
    "${Justly_SOURCE_DIR}/tests/share/*"
)
set(test_share_stamp "${CMAKE_CURRENT_BINARY_DIR}/test_share.stamp")
# multi-config generators (e.g. Visual Studio) add a per-config subfolder
get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if (multi_config)
    set(build_runtime_folder "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>")
else()
    set(build_runtime_folder "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
endif()
set(build_share_folder "${build_runtime_folder}/../${share_sub_folder}")
add_custom_command(OUTPUT "${test_share_stamp}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${Justly_SOURCE_DIR}/share/" "${build_share_folder}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${Justly_SOURCE_DIR}/tests/share/" "${build_share_folder}"
    COMMAND ${CMAKE_COMMAND} -E touch "${test_share_stamp}"
    DEPENDS ${test_share_files}
)
add_custom_target(JustlyTestShare DEPENDS "${test_share_stamp}")

foreach(test_target IN LISTS test_targets)
    # listing the header gets moc to process the class's Q_OBJECT
    qt_add_executable(${test_target}
        "${test_target}/${test_target}.cpp"
        "${test_target}/${test_target}.hpp"
    )
    target_link_libraries(${test_target} PRIVATE JustlyTestFixture)
    add_dependencies(${test_target} JustlyTestShare)
endforeach()

# reads exported audio back in
target_link_libraries(ExportTests PRIVATE ${sndfile_target})

# the test executables aren't bundles. On MacOS, they go inside Justly's
# bundle, so that the deploy script in the top-level CMakeLists.txt fixes
# them up together with Justly, and the tests run against what Justly ships
if (APPLE)
    set(test_runtime_folder "Justly.app/Contents/MacOS")
    set(test_share_folder "Justly.app/Contents/${share_sub_folder}")
else()
    set(test_runtime_folder "bin")
    set(test_share_folder "${share_sub_folder}")
endif()

install(TARGETS ${test_targets} RUNTIME DESTINATION "${test_runtime_folder}")
install(DIRECTORY "${Justly_SOURCE_DIR}/tests/share/"
    DESTINATION "${test_share_folder}")

# the top-level CMakeLists.txt's deploy script needs these
set(test_targets ${test_targets} PARENT_SCOPE)
set(test_runtime_folder ${test_runtime_folder} PARENT_SCOPE)

# qt_import_plugins won't work for platform plugins, so where Qt is
# bundled, the offscreen plugin needs to be deployed manually. On Linux,
# the system's Qt finds its own. Called from the top-level CMakeLists.txt,
# since install rules run in the order they're declared, and this has to run
# after the deploy script there
function(justly_install_offscreen_plugin)
    if (LINUX)
        return()
    endif()

    if (APPLE)
        set(platform_plugin_subfolder "Justly.app/Contents/PlugIns/platforms")
    else()
        set(platform_plugin_subfolder "bin/platforms")
    endif()
    set(platform_plugin_folder "\${CMAKE_INSTALL_PREFIX}/${platform_plugin_subfolder}")
    set(platform_plugin_path "${platform_plugin_folder}/$<TARGET_FILE_NAME:Qt6::QOffscreenIntegrationPlugin>")

    # install(IMPORTED_RUNTIME_ARTIFACTS) doesn't reliably resolve this
    # plugin's location, so copy it manually via $<TARGET_FILE:...>
    install(CODE "
        file(MAKE_DIRECTORY \"${platform_plugin_folder}\")
        file(COPY_FILE
            \"$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>\"
            \"${platform_plugin_path}\"
        )
    ")

    if (APPLE)
        # set the rpath for the platform plugin
        install(CODE "
            execute_process(COMMAND install_name_tool -add_rpath
                \"@loader_path/../../Frameworks\"
                \"${platform_plugin_path}\"
            )
        ")
    endif()
endfunction()

# one per build dir, so separate builds can't see each other's leftover files
set(test_install_folder "${CMAKE_BINARY_DIR}/test_install")

# installs the whole project, not just this directory, since the tests run
# against the deployed Justly
add_custom_target(install_tests ALL
    COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR}
    --prefix ${test_install_folder}
    --config $<CONFIG>
)
add_dependencies(install_tests Justly ${test_targets})

# one CTest test per suite, run from the install tree so they only see
# what got deployed
foreach(test_target ${test_targets})
    set(run_tests_args "")
    if (WIN32)
        # test output doesn't get piped to stdout on windows
        set(run_tests_args -o "${test_target}_output.txt,txt")
    endif()
    add_test(NAME ${test_target}
        COMMAND "${test_install_folder}/${test_runtime_folder}/${test_target}" ${run_tests_args}
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    )
    # the tests create real widgets, which needs a display -- CI runners
    # don't have one, so force Qt's software-rendered offscreen backend
    set_tests_properties(${test_target} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endforeach()
