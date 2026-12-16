cmake_minimum_required(VERSION 3.16)

project(PathScan
    VERSION 1.0.0
    LANGUAGES C CXX
)

option(PATHSCAN_BUILD_EXAMPLE "Build the simple command-line example" ON)
option(PATHSCAN_BUILD_CLI "Build CLI" OFF)
option(PATHSCAN_BUILD_C_TESTS "Build C tests" ON)
option(PATHSCAN_BUILD_CPP_TESTS "Build C++ unit tests" ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(FetchContent)

if (CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX
        "${PROJECT_BINARY_DIR}/install"
        CACHE PATH "Install path" FORCE
    )
endif ()


# ========================================
# Shared Library
# ========================================

add_library(PathScan SHARED
    src/PathScan.cpp
    src/PathScan_C.cpp
)

add_library(PathScan::PathScan ALIAS PathScan)

if (WIN32)
    target_compile_definitions(PathScan PRIVATE NOMINMAX)
endif ()

target_compile_features(PathScan PUBLIC cxx_std_17)

target_include_directories(PathScan
    PUBLIC
        $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

set_target_properties(PathScan PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN YES
    VERSION ${PROJECT_VERSION}
    SOVERSION 1
)


# ========================================
# Compile Options
# ========================================

if (WIN32)
    target_compile_definitions(PathScan PRIVATE PATHSCAN_BUILD)
endif ()

if (MSVC)
    target_compile_options(PathScan PRIVATE /W4 /EHsc)
else ()
    target_compile_options(PathScan PRIVATE -Wall -Wextra -Wpedantic)
endif ()


# ========================================
# Examples
# ========================================

if (PATHSCAN_BUILD_EXAMPLE)
    add_executable(pathscan_example
        examples/main.cpp
    )
    target_link_libraries(pathscan_example PRIVATE PathScan::PathScan)
    target_compile_features(pathscan_example PRIVATE cxx_std_17)
endif ()


# ========================================
# CLI
# ========================================
if (PATHSCAN_BUILD_CLI)
    FetchContent_Declare(
            CLI11
            GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
            GIT_TAG v2.7.2
    )
    FetchContent_MakeAvailable(CLI11)
    add_executable(pathscan_cli
        cli/pathscan_cli.cpp
    )
    target_link_libraries(pathscan_cli PRIVATE PathScan::PathScan)
    target_compile_features(pathscan_cli PRIVATE cxx_std_17)
endif ()

# ========================================
# C++ API Test
# ========================================

if (PATHSCAN_BUILD_CPP_TESTS)
    if (POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif ()

    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    include(GoogleTest)
    add_executable(pathscan_test_cpp_api
        tests/cpp/test_cpp_api.cpp
    )
    target_link_libraries(pathscan_test_cpp_api PRIVATE PathScan::PathScan GTest::gtest_main)
    target_compile_features(pathscan_test_cpp_api PRIVATE cxx_std_17)
    gtest_discover_tests(pathscan_test_cpp_api)
endif ()


# ========================================
# C API Test
# ========================================

if (PATHSCAN_BUILD_C_TESTS)
    enable_testing()
    add_executable(pathscan_test_c_api
        tests/c/test_c_api.c
    )
    target_link_libraries(pathscan_test_c_api PRIVATE PathScan::PathScan)
    target_compile_features(pathscan_test_c_api PRIVATE c_std_11)

    # Force C++ linker for the final executable.
    # The .c source file is still compiled as C.
    set_target_properties(pathscan_test_c_api PROPERTIES LINKER_LANGUAGE CXX)
    add_test(NAME PathScan.C.API COMMAND pathscan_test_c_api)
endif ()


# ========================================
# Install
# ========================================

install(TARGETS PathScan
    EXPORT PathScanTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(
    FILES
        include/PathScan.h
        include/PathScan_C.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(EXPORT PathScanTargets
    FILE PathScanTargets.cmake
    NAMESPACE PathScan::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/PathScan
)

# Generate PathScanConfig.cmake
configure_package_config_file(
    ${PROJECT_SOURCE_DIR}/cmake/PathScanConfig.cmake.in
    ${PROJECT_BINARY_DIR}/PathScanConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/PathScan
)

# Generate version file
write_basic_package_version_file(
    ${PROJECT_BINARY_DIR}/PathScanConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

# Install config files
install(
    FILES
        ${PROJECT_BINARY_DIR}/PathScanConfig.cmake
        ${PROJECT_BINARY_DIR}/PathScanConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/PathScan
)
