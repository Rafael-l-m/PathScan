# PathScan CMake Integration

This document explains how to build, install, and integrate PathScan into CMake-based projects.

## 1. Requirements

- CMake 3.16 or later, subject to enabled dependency configuration.
- C++17-compatible compiler.
- C11-compatible compiler when building C API tests.
- Git and internet access when FetchContent dependencies are required.

## 2. Build from Source

Clone the repository:

```bash
git clone https://github.com/Rafael-l-m/PathScan.git
cd PathScan
```

Configure the project:

```bash
cmake -S . -B build
```

Build:

```bash
cmake --build build --config Release
```

PathScan is currently configured as a shared library.

## 3. Build Options

The following CMake options are available:

| Option | Default | Description |
|---|---|---|
| `PATHSCAN_BUILD_EXAMPLE` | `ON` | Build the command-line example. |
| `PATHSCAN_BUILD_C_TESTS` | `ON` | Build C API tests. |
| `PATHSCAN_BUILD_CPP_TESTS` | `ON` | Build C++ API tests. |

### Disable Optional Targets

```bash
cmake -S . -B build \
    -DPATHSCAN_BUILD_EXAMPLE=OFF \
    -DPATHSCAN_BUILD_C_TESTS=OFF \
    -DPATHSCAN_BUILD_CPP_TESTS=OFF
```

This configuration builds only the PathScan library.

### External Dependencies

PathScan uses CMake FetchContent for optional development dependencies.

| Dependency | Version | Used By |
|---|---|---|
| CLI11 | v2.7.2 | Command-line example |
| GoogleTest | v1.18.0 | C++ tests |

These dependencies are downloaded when their corresponding build options are enabled.

Disabling the example and C++ tests avoids fetching CLI11 and GoogleTest.

## 4. Run Tests

Build with tests enabled:

```bash
cmake -S . -B build
cmake --build build --config Release
```

Run all registered tests:

```bash
ctest --test-dir build --output-on-failure
```

The project provides:

- `pathscan_test_c_api`
- `pathscan_test_cpp_api`

## 5. Installation

### Default Installation

By default, PathScan sets its installation prefix to:

```text
<build-directory>/install
```

Install:

```bash
cmake --install build --config Release
```

### Custom Installation Prefix

Configure a custom prefix:

```bash
cmake -S . -B build \
    -DCMAKE_INSTALL_PREFIX=/path/to/pathscan
```

Build and install:

```bash
cmake --build build --config Release

cmake --install build --config Release
```

### Installed Files

The installation includes the public headers, shared library, and CMake package configuration.

The expected layout is:

```text
install/
├── include/
│   ├── PathScan.h
│   └── PathScan_C.h
├── lib/
│   ├── libPathScan.so
│   └── cmake/
│       └── PathScan/
│           ├── PathScanTargets.cmake
│           ├── PathScanConfig.cmake
│           └── PathScanConfigVersion.cmake
└── bin/
```

Actual library locations and filenames depend on the target platform and GNUInstallDirs configuration.

On Windows, the runtime DLL is installed under the runtime binary directory, while the import library is installed under the archive library directory.

## 6. CMake Package Integration

PathScan exports the following CMake target:

```cmake
PathScan::PathScan
```

After installation, consumer projects can use `find_package()`.

### Example Consumer Project

```cmake
cmake_minimum_required(VERSION 3.16)

project(MyApplication LANGUAGES C CXX)

find_package(PathScan CONFIG REQUIRED)

add_executable(my_application main.c)

target_link_libraries(my_application
    PRIVATE PathScan::PathScan
)
```

The imported target provides the installed include directory and library linkage.

### Include the C API

```c
#include <PathScan_C.h>
```

### Configure Package Search Path

If PathScan was installed to a custom location, specify the installation prefix:

```bash
cmake -S . -B build \
    -DCMAKE_PREFIX_PATH=/path/to/pathscan
```

Alternatively, specify the package directory directly:

```bash
cmake -S . -B build \
    -DPathScan_DIR=/path/to/pathscan/lib/cmake/PathScan
```

On platforms where the library directory differs, use the actual package installation directory.

## 7. Shared Library Deployment

PathScan is currently built using:

```cmake
add_library(PathScan SHARED ...)
```

Consumer applications must be able to locate the shared library at runtime.

### Windows

Ensure the PathScan DLL is available through the application's executable directory or the system DLL search path.

### Linux

Configure the runtime library search path, for example:

```bash
export LD_LIBRARY_PATH=/path/to/pathscan/lib:$LD_LIBRARY_PATH
```

### macOS

Ensure the dynamic library can be located through the application's runtime library search configuration.

## 8. Exported Target Properties

PathScan exports:

```cmake
PathScan::PathScan
```

The target provides:

- Shared library linkage.
- Public include directories.
- C++17 compile feature requirements.

The public API is C-compatible, while the implementation is written in C++17.

A C application can link against the library through CMake. The final executable must use a linker capable of resolving the C++ runtime dependencies.

The project demonstrates this for its C API test by setting:

```cmake
set_target_properties(pathscan_test_c_api PROPERTIES
    LINKER_LANGUAGE CXX
)
```

## 9. Build Without Optional Dependencies

To build the library without the example and GoogleTest:

```bash
cmake -S . -B build \
    -DPATHSCAN_BUILD_EXAMPLE=OFF \
    -DPATHSCAN_BUILD_CPP_TESTS=OFF \
    -DPATHSCAN_BUILD_C_TESTS=ON
```

To build only the shared library:

```bash
cmake -S . -B build \
    -DPATHSCAN_BUILD_EXAMPLE=OFF \
    -DPATHSCAN_BUILD_CPP_TESTS=OFF \
    -DPATHSCAN_BUILD_C_TESTS=OFF
```

## 10. Integration Notes

- PathScan currently provides a shared library rather than a static library.
- The public C API is declared in `PathScan_C.h`.
- The library requires a compatible C++ runtime.
- The exported target is named `PathScan::PathScan`.
- External dependencies are used for optional examples and tests, not as public runtime dependencies of the library.
