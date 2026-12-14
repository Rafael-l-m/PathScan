# PathScan

**PathScan** is a lightweight, cross-platform file and executable discovery library written in C++17, with a C-compatible API.

It provides a simple interface for recursively searching files across multiple directory roots, with configurable scanning depth, result limits, hidden-file handling, symbolic link traversal, and executable filtering.

# Table of Contents
- [Features](#features)
- [Project Structure](#project-structure)
- [Build](#build-from-source)
    - [Requirements](#requirements)
    - [Configure](#configure)
    - [Buid](#build)
    - [Build Options](#build-options)
    - [Run Tests](#run-tests)
    - [Install](#install)
- [CMake Integration](#cmake-integration)
    - [CMakeLists](#cmakeliststxt)
    - [Include the API](#include-the-api)
    - [Custom Installation Prefix](#custom-installation-prefix)
- [Test](#testing)
- [C API](#c-api-overview)
- [Quick Start](#quick-start)
    - [Include the C API](#include-the-c-api)
    - [Initialize](#initialize)
    - [Search File](#search-for-a-file)
    - [Search Executable](#search-for-an-executable)
    - [Search Executables](#search-for-executables)
- [Configuration](#configuration)
    - [Limit Scanning Depth Example](#example-limit-scanning-depth)
    - [Exclude Hidden Entries Example](#example-exclude-hidden-entries)
    - [Search Executable Files Only Example](#example-search-executable-files-only)
    - [Enable Symbolic Link Traversal Example](#example-enable-symbolic-link-traversal)
- [Result Structure](#result-structure)
- [Status Codes](#status-codes)
- [Logging](#logging)
- [Memory Management](#memory-management)
- [Platform Supported](#platform-support)
- [Limitations](#limitations)
- [Documentation](#documentation)
- [License](#license)

## Features

- **Cross-platform** — Windows, Linux, and macOS.
- **C-compatible API** — Integrate with C, C++, and other languages supporting C ABI interoperability.
- **Recursive scanning** — Search multiple directory roots.
- **Configurable depth** — Limit directory traversal depth.
- **Result limiting** — Set a maximum number of matching results.
- **Hidden entry filtering** — Include or exclude hidden files and directories.
- **Symbolic link handling** — Optionally follow directory symbolic links.
- **Executable detection** — Identify and filter executable files.
- **Case-insensitive matching** — Optional ASCII case-insensitive filename comparison.
- **UTF-8 path support** — Accept and return UTF-8 paths.
- **Logging callbacks** — Receive diagnostic messages through a user-defined callback.
- **Explicit memory management** — Release allocated results using `ps_free()`.

## Project Structure

```text
PathScan/
├── include/
│   ├── PathScan.h
│   └── PathScan_C.h
├── src/
│   ├── PathScan.cpp
│   └── PathScan_C.cpp
├── examples/
│   └── main.cpp
├── tests/
│   ├── c/
│   │   └── test_c_api.c
│   └── cpp/
│       └── test_cpp_api.cpp
├── cmake/
│   └── PathScanConfig.cmake.in
├── docs/
│   ├── API.md
│   ├── CMakeIntegration.md
│   ├── PathScanPreset.json
│   └── PlatformNotes.md
├── CMakeLists.txt
├── LICENSE
└── README.md
```
## Build from Source

PathScan uses CMake and requires a C++17-compatible compiler.

See [CMake Integration](docs/CMakeIntegration.md) for build options, installation, and integration instructions.

### Requirements

- CMake 3.16 or later.
- C++17 compatible compiler.
- C11 compatible compiler for C API tests.
- Internet connection when building the example or C++ tests, as external dependencies may be downloaded through CMake FetchContent.

### Configure

```bash
cmake -S . -B build
```

### Build

```bash
cmake --build build --config Release
```

### Build Options

PathScan provides the following CMake options:

| Option | Default | Description |
|---|---|---|
| `PATHSCAN_BUILD_EXAMPLE` | `ON` | Build the command-line example. |
| `PATHSCAN_BUILD_C_TESTS` | `ON` | Build C API tests. |
| `PATHSCAN_BUILD_CPP_TESTS` | `ON` | Build C++ API tests. |

To disable optional targets:

```bash
cmake -S . -B build \
    -DPATHSCAN_BUILD_EXAMPLE=OFF \
    -DPATHSCAN_BUILD_CPP_TESTS=OFF
```

### Run Tests

```bash
ctest --test-dir build --output-on-failure
```

### Install

```bash
cmake --install build --config Release
```

By default, PathScan installs into the `install` directory inside the build directory when CMake uses its default installation prefix.

To specify a custom installation directory:

```bash
cmake -S . -B build \
    -DCMAKE_INSTALL_PREFIX=/path/to/install

cmake --build build --config Release

cmake --install build --config Release
```

## CMake Integration

PathScan supports CMake package integration.

After installing PathScan, another CMake project can locate and link it using `find_package()`.

### CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.16)

project(MyApplication LANGUAGES C CXX)

find_package(PathScan CONFIG REQUIRED)

add_executable(my_application main.c)

target_link_libraries(my_application
    PRIVATE PathScan::PathScan
)
```

### Include the API

```c
#include <PathScan_C.h>
```

The exported CMake target automatically provides the installed include directory and library dependency.

### Custom Installation Prefix

If PathScan was installed to a custom directory:

```bash
cmake -S . -B build \
    -DCMAKE_PREFIX_PATH=/path/to/pathscan/install
```

Alternatively, specify the package directory directly:

```bash
cmake -S . -B build \
    -DPathScan_DIR=/path/to/install/lib/cmake/PathScan
```


## Testing

PathScan provides separate C and C++ test targets.

| Target | Description |
|---|---|
| `pathscan_test_c_api` | Tests the C-compatible API. |
| `pathscan_test_cpp_api` | Tests the C++ implementation/API. |

Run all registered tests:

```bash
ctest --test-dir build --output-on-failure
```

The C++ tests use GoogleTest, which is fetched through CMake FetchContent when enabled.

The command-line example uses CLI11, which is also fetched through FetchContent when enabled.

## C API Overview

PathScan exposes the following C API:

| Function | Description |
|---|---|
| `ps_init()` | Initialize scanning options with default values. |
| `ps_result_list_init()` | Initialize an empty result list. |
| `ps_find_file()` | Search for files by basename. |
| `ps_find_app()` | Search for executable applications. |
| `ps_free()` | Release memory owned by a result list. |

Detailed API documentation is available in [API.md](docs/API.md).

## Quick Start

### Include the C API

```c
#include <PathScan_C.h>
```

### Initialize

```c
ps_options options;
ps_result_list results;

ps_init(&options);
ps_result_list_init(&results);
```

### Search for a File

```c
#include <stdio.h>
#include <PathScan_C.h>

int main(void) {
    ps_options options;
    ps_result_list results;

    ps_init(&options);
    ps_result_list_init(&results);

    const char* roots[] = {
        "/usr/bin",
        "/usr/local/bin"
    };

    int status = ps_find_file(
        roots,
        2,
        "python3",
        &options,
        &results
    );

    if (status == PS_SUCCESS) {
        for (size_t i = 0; i < results.count; ++i) {
            printf("%s\n", results.items[i].path);
        }
    }

    ps_free(&results);

    return status;
}
```

### Search for an Executable

```c
ps_options options;
ps_result_list results;

ps_init(&options);
ps_result_list_init(&results);

const char* roots[] = {
    "/usr/bin",
    "/usr/local/bin"
};

int status = ps_find_app(
    roots,
    2,
    "python3",
    &options,
    &results
);

if (status == PS_SUCCESS) {
    for (size_t i = 0; i < results.count; ++i) {
        printf("%s\n", results.items[i].path);
    }
}

ps_free(&results);
```

### Search for Executables

Use `ps_find_app()` to search for executable applications.

```c
ps_options options;
ps_result_list results;

ps_init(&options);
ps_result_list_init(&results);

const char* roots[] = {
    "/usr/bin",
    "/usr/local/bin"
};

int status = ps_find_app(
    roots,
    2,
    "python3",
    &options,
    &results
);

if (status == PS_SUCCESS) {
    for (size_t i = 0; i < results.count; ++i) {
        printf("%s\n", results.items[i].path);
    }
}

ps_free(&results);
```

Platform-specific behavior:

- **Windows:** Automatically appends `.exe` if the supplied name has no extension.
- **Linux:** Matches the supplied executable basename.
- **macOS:** Matches the actual executable filename inside `AppName.app/Contents/MacOS`.

`ps_find_app()` always enables executable filtering, regardless of the supplied `executable_only` option.

For platform-specific executable matching behavior, see [Platform Notes](docs/PlatformNotes.md).

## Configuration

PathScan uses `ps_options` to configure scanning behavior.

| Option | Default | Description |
|---|---:|---|
| `max_depth` | `0` | Maximum directory traversal depth. `0` means unlimited. |
| `max_results` | `0` | Maximum number of matching results. `0` means unlimited. |
| `include_hidden` | `1` | Include hidden entries. |
| `follow_symlinks` | `0` | Follow directory symbolic links. |
| `executable_only` | `0` | Return executable files only. |
| `case_insensitive` | `1` | Use ASCII case-insensitive filename matching. |
| `log_callback` | `NULL` | Optional logging callback. |
| `log_user_data` | `NULL` | User-defined callback data. |

### Example: Limit scanning depth

```c
options.max_depth = 2;
```

This allows scanning up to two subdirectory levels below each root.

### Example: Exclude hidden entries

```c
options.include_hidden = 0;
```

### Example: Search executable files only

```c
options.executable_only = 1;
```

### Example: Enable symbolic link traversal

```c
options.follow_symlinks = 1;
```

PathScan tracks visited directory identities to prevent recursive symbolic link cycles when following directory symlinks.

## Result Structure

Each matching file is represented by `ps_result`.

| Field | Type | Description |
|---|---|---|
| `path` | `char*` | UTF-8 absolute file path. |
| `size_bytes` | `uint64_t` | File size in bytes. |
| `is_directory` | `uint32_t` | Reserved for future directory-search support; currently always `0`. |
| `is_executable` | `uint32_t` | Whether the file is considered executable. |

The result list is represented by `ps_result_list`.

| Field | Type | Description |
|---|---|---|
| `items` | `ps_result*` | Array of search results. |
| `count` | `size_t` | Number of returned results. |
| `skipped_errors` | `size_t` | Number of filesystem errors encountered and skipped. |
| `truncated` | `uint32_t` | Indicates whether additional matching results existed beyond the result limit. |

## Status Codes

| Code | Value | Description |
|---|---:|---|
| `PS_SUCCESS` | `0` | Operation completed successfully. |
| `PS_ERROR_INVALID_ARGUMENT` | `1` | Invalid function arguments. |
| `PS_ERROR_OUT_OF_MEMORY` | `2` | Memory allocation failed. |
| `PS_ERROR_INTERNAL` | `3` | Unexpected internal error. |

A successful status does not necessarily mean every directory was scanned successfully. Check `skipped_errors` for filesystem errors.

## Logging

PathScan supports an optional logging callback.

```c
void my_logger(
    ps_log_level level,
    const char* message,
    void* user_data
) {
    printf("[PathScan] %s\n", message);
}
```

Register the callback:

```c
options.log_callback = my_logger;
options.log_user_data = NULL;
```

Available logging levels:

- `PS_LOG_DEBUG`
- `PS_LOG_INFO`
- `PS_LOG_WARN`
- `PS_LOG_ERROR`

The callback must not throw exceptions across the C API boundary.

## Memory Management

PathScan allocates result arrays and path strings internally.

Follow these rules:

1. Initialize a result list using `ps_result_list_init()` or `{0}` before its first search.
2. Do not initialize an already populated result list again.
3. Call `ps_free()` when results are no longer needed.
4. Do not manually free individual result paths or the result array.

`ps_free()` releases all memory owned by the result list and resets its fields.

See [API.md](docs/API.md) for memory ownership rules.

## Platform Support

| Platform | Executable Detection | Hidden Entry Detection |
|---|---|---|
| Windows | `.exe`, `.com`, `.bat`, `.cmd` extensions | Leading dot or Windows hidden attribute |
| Linux | Execute permission check | Leading dot |
| macOS | Execute permission check | Leading dot |

See [PlatformNotes.md](docs/PlatformNotes.md) for details.

## Limitations

- Filename matching is based on the basename, not wildcard or regular-expression patterns.
- Case-insensitive matching is ASCII-only, not full Unicode case folding.
- Only regular files are returned.
- Directory results are not currently supported.
- Search results are not guaranteed to be sorted.
- Filesystem access errors are skipped and reported through `skipped_errors`.
- `max_results` limits returned matches, not the number of directories visited.

## Documentation

- [API Reference](docs/API.md)
- [CMake Integration](docs/CMakeIntegration.md)
- [Platform Notes](docs/PlatformNotes.md)
- [Scanning Presets](docs/PathScanPreset.json)

## License

See [LICENSE](LICENSE.txt) for license information.
