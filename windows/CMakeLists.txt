# normalize path separators
cmake_policy(SET CMP0207 NEW)

set(runtime_dep_executables)
foreach(app_target Justly ${test_targets})
    list(APPEND runtime_dep_executables "$<TARGET_FILE:${app_target}>")
endforeach()

# this is done by hand with file(GET_RUNTIME_DEPENDENCIES) rather than
# install(RUNTIME_DEPENDENCY_SET), because some optional Windows OS
# components (attestation, performance-diagnostics, trust-decision
# sensors -- e.g. AzureAttestManager.dll, PdmUtilities.dll) show up as
# dependencies but aren't necessarily present as real files on any
# given machine, including the CI runner, no matter how the exclude
# regexes are written; install(RUNTIME_DEPENDENCY_SET) treats any
# unresolved dependency as an unconditional hard error with no way to
# opt out, so it can't tolerate that. Doing it by hand lets us just
# warn and move on instead, which is fine since those aren't ones we
# could bundle even if we wanted to.
install(CODE "
    # cmake_policy() at configure time doesn't carry into this script --
    # it runs as its own separate invocation at install time -- so it
    # has to be set again here, otherwise file(GET_RUNTIME_DEPENDENCIES)
    # matches POST_EXCLUDE_REGEXES against paths with mixed slash
    # direction and case, which can dodge the regex below entirely
    cmake_policy(SET CMP0207 NEW)
    file(GET_RUNTIME_DEPENDENCIES
        RESOLVED_DEPENDENCIES_VAR resolved_deps
        UNRESOLVED_DEPENDENCIES_VAR unresolved_deps
        EXECUTABLES ${runtime_dep_executables}
        DIRECTORIES \"${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}$<$<CONFIG:Debug>:/debug>/bin\"
        PRE_EXCLUDE_REGEXES \"^api-ms-\" \"^ext-ms-\" \"^qt6\"
        POST_EXCLUDE_REGEXES \".*/[Ss]ystem32/.*[.]dll\"
    )
    if(unresolved_deps)
        message(WARNING \"Skipping unresolved runtime dependencies (assumed to be optional Windows OS components not bundled anyway): \${unresolved_deps}\")
    endif()
    file(INSTALL \${resolved_deps} DESTINATION \"\${CMAKE_INSTALL_PREFIX}/bin\")
")

# an installer, with the WIX generator, that adds Justly to the start menu
# and opens songs and scores with it. Needs the wix .NET tool and its UI
# extension, see .github/workflows/workflow.yaml. include(CPack) in the
# top-level CMakeLists.txt reads these, so they go in its scope
set(CPACK_PACKAGE_VENDOR "Brandon Taylor" PARENT_SCOPE)
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Justly" PARENT_SCOPE)
set(CPACK_PACKAGE_EXECUTABLES "Justly" "Justly" PARENT_SCOPE)
set(CPACK_WIX_VERSION 4 PARENT_SCOPE)
# stays the same across versions, so new versions replace old ones
set(CPACK_WIX_UPGRADE_GUID "05B4C9B0-F007-43F4-8F67-D06D49B6E20A" PARENT_SCOPE)
set(CPACK_WIX_PRODUCT_ICON "${CMAKE_CURRENT_SOURCE_DIR}/Justly.ico" PARENT_SCOPE)
set(CPACK_WIX_PROGRAM_MENU_FOLDER "." PARENT_SCOPE)
set(CPACK_WIX_PATCH_FILE "${CMAKE_CURRENT_SOURCE_DIR}/file_types.xml" PARENT_SCOPE)
# WIX takes a .txt or .rtf license
configure_file("${Justly_SOURCE_DIR}/LICENSE.md"
    "${CMAKE_BINARY_DIR}/LICENSE.txt" COPYONLY)
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_BINARY_DIR}/LICENSE.txt" PARENT_SCOPE)
# otherwise x64
if (CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "ARM64")
    set(CPACK_WIX_ARCHITECTURE "arm64" PARENT_SCOPE)
endif()
