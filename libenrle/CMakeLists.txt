# libenrle — EnRLE (DLPC900 Enhanced RLE) / BaRLE (Basic RLE) codec library.
#
# Builds standalone (cmake -S libenrle -B build) or as an add_subdirectory()
# subproject. Static CRT (/MT) across all configs, matching the paper repo.
cmake_minimum_required(VERSION 3.16)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(libenrle VERSION 0.1.0 LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(ENRLE_BUILD_PLUGIN "Build the enrle_codec.dll codec-plugin target" ON)
option(ENRLE_BUILD_TESTS  "Build Google Test unit tests" ON)

if(MSVC)
    add_compile_options(/W3 /wd4819 /EHsc)
    # Static CRT (/MT) for every config — same rule as the repo top level.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
else()
    add_compile_options(-Wall -Wextra)
endif()

# ============================================================================
# libenrle static library (Basic + Enhanced modes in one library)
# ============================================================================
add_library(enrle STATIC
    src/enrle_encoder.cpp
    src/enrle_decoder.cpp
    src/enrle_header.cpp
)
target_include_directories(enrle PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

# ============================================================================
# Optional plugin shell: SHARED target producing enrle_codec.dll
# (plugin ABI v2 — see plugin/codec-api/ezcplugin.h)
# ============================================================================
if(ENRLE_BUILD_PLUGIN)
    add_library(enrle_plugin SHARED plugin/enrle_plugin.cpp)
    set_target_properties(enrle_plugin PROPERTIES OUTPUT_NAME "enrle_codec" PREFIX "")
    target_include_directories(enrle_plugin PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/plugin/codec-api")
    target_link_libraries(enrle_plugin PRIVATE enrle)
endif()

# ============================================================================
# Unit tests (Google Test)
# Google Test resolution: prefer the vendored deps/gtest/<pin> (static /MT
# libs under the repo root, version pinned by deps/versions.json); fall back
# to a vcpkg x64-windows-static install. Only gtest.lib is required — the
# test target carries its own main().
# ============================================================================
if(ENRLE_BUILD_TESTS)
    set(_enrle_gtest_ver "1.17.0")
    set(_enrle_deps_root "${CMAKE_CURRENT_SOURCE_DIR}/../deps")
    set(_enrle_versions_json "${_enrle_deps_root}/versions.json")
    if(EXISTS "${_enrle_versions_json}")
        file(READ "${_enrle_versions_json}" _enrle_versions_raw)
        string(REGEX MATCH "\"gtest\"[ \t]*:[ \t]*\"([^\"]+)\"" _enrle_gtest_m "${_enrle_versions_raw}")
        if(_enrle_gtest_m)
            set(_enrle_gtest_ver "${CMAKE_MATCH_1}")
        endif()
    endif()

    set(_enrle_gtest_roots "")
    set(_enrle_gtest_deps_dir "${_enrle_deps_root}/gtest/${_enrle_gtest_ver}")
    if(EXISTS "${_enrle_gtest_deps_dir}/include/gtest/gtest.h"
       AND EXISTS "${_enrle_gtest_deps_dir}/lib/gtest.lib")
        list(APPEND _enrle_gtest_roots "${_enrle_gtest_deps_dir}")
    endif()
    if(DEFINED ENV{VCPKG_ROOT} AND EXISTS "$ENV{VCPKG_ROOT}/installed/x64-windows-static/lib/gtest.lib")
        list(APPEND _enrle_gtest_roots "$ENV{VCPKG_ROOT}/installed/x64-windows-static")
    endif()
    if(EXISTS "E:/vcpkg/installed/x64-windows-static/lib/gtest.lib")
        list(APPEND _enrle_gtest_roots "E:/vcpkg/installed/x64-windows-static")
    endif()
    if(EXISTS "D:/vcpkg/installed/x64-windows-static/lib/gtest.lib")
        list(APPEND _enrle_gtest_roots "D:/vcpkg/installed/x64-windows-static")
    endif()

    set(ENRLE_GTEST_INCLUDE "")
    set(ENRLE_GTEST_LIB "")
    foreach(_enrle_root IN LISTS _enrle_gtest_roots)
        if(EXISTS "${_enrle_root}/lib/gtest.lib" AND EXISTS "${_enrle_root}/include/gtest/gtest.h")
            set(ENRLE_GTEST_INCLUDE "${_enrle_root}/include")
            set(ENRLE_GTEST_LIB "${_enrle_root}/lib/gtest.lib")
            break()
        endif()
    endforeach()
    if(NOT EXISTS "${ENRLE_GTEST_LIB}")
        message(FATAL_ERROR
            "gtest static libs not found under deps/gtest/${_enrle_gtest_ver} or a "
            "vcpkg x64-windows-static install.\n"
            "  Build with -DENRLE_BUILD_TESTS=OFF to skip tests,\n"
            "  Or install once: vcpkg install gtest:x64-windows-static")
    endif()
    message(STATUS "libenrle using gtest: ${ENRLE_GTEST_LIB}")

    enable_testing()
    add_executable(enrle_tests
        tests/enrle_unittests_main.cpp
        tests/test_enrle_boundaries.cpp
        tests/test_enrle_compat.cpp
        tests/test_enrle_roundtrip.cpp
        tests/test_enrle_spec_examples.cpp
    )
    target_include_directories(enrle_tests PRIVATE "${ENRLE_GTEST_INCLUDE}")
    target_link_libraries(enrle_tests PRIVATE enrle "${ENRLE_GTEST_LIB}")

    add_test(NAME enrle_unit_tests COMMAND enrle_tests --gtest_brief=1)

    # Convenience: `cmake --build . --target run_enrle_tests`
    add_custom_target(run_enrle_tests
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure -C $<CONFIG>
        DEPENDS enrle_tests
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        COMMENT "Run libenrle unit tests (ctest)")
endif()
