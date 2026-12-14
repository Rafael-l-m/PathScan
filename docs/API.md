# PathScan C API Reference

This document describes the public C-compatible API exposed by `PathScan_C.h`.

## 1. Header

```c
#include <PathScan_C.h>
```

The API is compatible with C and C++ applications.

The implementation is written in C++17, but the public functions use C linkage.

## 2. Status Codes

All search functions return an integer status code.

| Constant | Value | Description |
|---|---:|---|
| `PS_SUCCESS` | `0` | Operation completed successfully. |
| `PS_ERROR_INVALID_ARGUMENT` | `1` | One or more required arguments are invalid. |
| `PS_ERROR_OUT_OF_MEMORY` | `2` | Memory allocation failed. |
| `PS_ERROR_INTERNAL` | `3` | An unexpected internal exception occurred. |

A successful return does not guarantee that every directory was scanned successfully. Check `skipped_errors` in the result list.

## 3. Logging

### Log Levels

```c
typedef enum ps_log_level {
    PS_LOG_DEBUG = 0,
    PS_LOG_INFO  = 1,
    PS_LOG_WARN  = 2,
    PS_LOG_ERROR = 3
} ps_log_level;
```

### Callback Definition

```c
typedef void (*ps_log_callback)(
    ps_log_level level,
    const char* message,
    void* user_data
);
```

The callback receives:

| Parameter | Description |
|---|---|
| `level` | Severity of the log message. |
| `message` | Null-terminated UTF-8 message. |
| `user_data` | User-defined pointer passed through `log_user_data`. |

### Example

```c
#include <stdio.h>
#include <PathScan_C.h>

static void logger(
    ps_log_level level,
    const char* message,
    void* user_data
) {
    (void)user_data;

    printf("[PathScan:%d] %s\n", (int)level, message);
}
```

Register the callback:

```c
options.log_callback = logger;
options.log_user_data = NULL;
```

**Important:** Logging callbacks must not throw exceptions across the C API boundary. Callbacks should also avoid performing operations that recursively invoke the same scanning API.

## 4. Options

### Structure

```c
typedef struct ps_options {
    uint32_t max_depth;
    uint64_t max_results;
    uint32_t include_hidden;
    uint32_t follow_symlinks;
    uint32_t executable_only;
    uint32_t case_insensitive;

    ps_log_callback log_callback;
    void* log_user_data;
} ps_options;
```

### Option Reference

| Field | Default | Description |
|---|---:|---|
| `max_depth` | `0` | Maximum directory traversal depth. |
| `max_results` | `0` | Maximum number of returned matches. |
| `include_hidden` | `1` | Include hidden files and directories. |
| `follow_symlinks` | `0` | Follow directory symbolic links. |
| `executable_only` | `0` | Return executable files only. |
| `case_insensitive` | `1` | Enable ASCII case-insensitive matching. |
| `log_callback` | `NULL` | Optional logging callback. |
| `log_user_data` | `NULL` | User-defined callback data. |

All integer flags use `1` for enabled and `0` for disabled.

### Maximum Depth

`max_depth` controls recursive directory traversal.

| Value | Behavior |
|---:|---|
| `0` | Unlimited recursion. |
| `1` | Scan the root directory and one subdirectory level. |
| `2` | Scan the root directory and two subdirectory levels. |

The root directory itself is not counted as a subdirectory level.

### Maximum Results

`max_results` limits the number of matching files returned.

| Value | Behavior |
|---:|---|
| `0` | No result limit. |
| `N` | Return at most N matching files. |

When the result limit is reached, scanning continues until another matching file is found.

This allows `truncated` to accurately indicate whether additional matching results existed.

### Hidden Entries

When `include_hidden` is disabled:

- Entries beginning with `.` are excluded.
- On Windows, entries with the hidden file attribute are also excluded.
- Hidden directories are excluded from traversal.

### Symbolic Links

When `follow_symlinks` is enabled, directory symbolic links may be traversed.

PathScan tracks visited directory identities to prevent recursive directory cycles.

### Executable Filtering

When `executable_only` is enabled, only files considered executable by the platform-specific executable check are returned.

See [Platform Notes](PlatformNotes.md) for detection rules.

### Case Sensitivity

When `case_insensitive` is enabled, filename matching uses ASCII case-insensitive comparison.

This does not perform Unicode case folding.

## 5. Result Structures

### ps_result

```c
typedef struct ps_result {
    char* path;
    uint64_t size_bytes;
    uint32_t is_directory;
    uint32_t is_executable;
} ps_result;
```

| Field | Description |
|---|---|
| `path` | UTF-8 absolute file path. |
| `size_bytes` | File size in bytes. |
| `is_directory` | Reserved for future directory-search support; currently always `0`. |
| `is_executable` | `1` if considered executable; otherwise `0`. |

The `path` pointer is owned by the result list and remains valid until the list is released or cleared.

### ps_result_list

```c
typedef struct ps_result_list {
    ps_result* items;
    size_t count;
    size_t skipped_errors;
    uint32_t truncated;
} ps_result_list;
```

| Field | Description |
|---|---|
| `items` | Array of search results. |
| `count` | Number of returned results. |
| `skipped_errors` | Number of filesystem errors encountered and skipped. |
| `truncated` | Indicates whether additional matching results existed beyond the result limit. |

When `count` is zero, `items` is `NULL`.

## 6. API Functions

### ps_init

```c
void ps_init(ps_options* options);
```

Initializes a `ps_options` structure with safe default values.

Default configuration:

```c
max_depth       = 0;
max_results     = 0;
include_hidden  = 1;
follow_symlinks = 0;
executable_only = 0;
case_insensitive = 1;

log_callback    = NULL;
log_user_data   = NULL;
```

Parameters:

- `options`: Pointer to the options structure.

Passing `NULL` does nothing.

### ps_result_list_init

```c
void ps_result_list_init(ps_result_list* results);
```

Initializes an empty result list.

All fields are reset to zero or `NULL`.

**Important:** Only use this function on a fresh result list. Do not call it on a list that already owns allocated memory, as doing so would lose the existing allocation pointers.

A zero-initialized structure is also valid:

```c
ps_result_list results = {0};
```

### ps_find_file

```c
int ps_find_file(
    const char* const* roots,
    size_t root_count,
    const char* filename,
    const ps_options* options,
    ps_result_list* output
);
```

Searches for regular files whose basename matches the specified filename.

#### Parameters

| Parameter | Description |
|---|---|
| `roots` | Array of UTF-8 directory paths to search. |
| `root_count` | Number of entries in the roots array. |
| `filename` | Target filename to match. |
| `options` | Optional scanning configuration. `NULL` uses default options. |
| `output` | Initialized result list that receives the search results. |

The filename is matched against the basename of each regular file.

It is not a wildcard, regular-expression, or relative-path search.

#### Example

```c
const char* roots[] = {
    "/usr/bin",
    "/usr/local/bin"
};

ps_options options;
ps_result_list results = {0};

ps_init(&options);

int status = ps_find_file(
    roots,
    2,
    "python3",
    &options,
    &results
);
```

#### Return Value

Returns one of the defined `ps_status` values.

Invalid required arguments return `PS_ERROR_INVALID_ARGUMENT`.

Filesystem errors encountered during scanning are skipped and counted in `output->skipped_errors`.

### ps_find_app

```c
int ps_find_app(
    const char* const* roots,
    size_t root_count,
    const char* app_name,
    const ps_options* options,
    ps_result_list* output
);
```

Searches for executable files matching the supplied executable filename.

The function always enables executable filtering, regardless of the supplied `executable_only` setting.

#### Parameters

| Parameter | Description |
|---|---|
| `roots` | Array of UTF-8 directory paths. |
| `root_count` | Number of search roots. |
| `app_name` | Target executable basename. |
| `options` | Optional scanning configuration. `NULL` uses default options. |
| `output` | Initialized result list. |

#### Platform Behavior

**Windows**

Automatically appends `.exe` if the supplied name has no extension.

**Linux**

Matches the supplied basename.

**macOS**

Matches the actual executable filename inside:

```text
AppName.app/Contents/MacOS/
```

#### Example

```c
const char* roots[] = {
    "/usr/bin",
    "/usr/local/bin"
};

ps_options options;
ps_result_list results = {0};

ps_init(&options);

int status = ps_find_app(
    roots,
    2,
    "python3",
    &options,
    &results
);
```

### ps_free

```c
void ps_free(ps_result_list* results);
```

Releases all memory owned by the result list.

After calling this function:

- All result path strings are freed.
- The result array is freed.
- `items` becomes `NULL`.
- All counters and flags are reset to zero.

Safe to call on an empty initialized result list.

Passing `NULL` does nothing.

## 7. Memory Ownership

PathScan manages all memory allocated for search results.

The caller must initialize the result list before the first search.

Recommended lifecycle:

```c
ps_result_list results = {0};

ps_options options;
ps_init(&options);

int status = ps_find_file(
    roots,
    root_count,
    "target.txt",
    &options,
    &results
);

/* Use results here. */

ps_free(&results);
```

Rules:

1. Initialize a result list only once before its first use.
2. Do not call `ps_result_list_init()` on a populated result list.
3. Do not manually free `items` or individual `path` pointers.
4. Call `ps_free()` when results are no longer needed.
5. A result list must not be shared between concurrent operations without external synchronization.

Search functions clear an existing initialized output list before scanning. Therefore, a previously populated result list can be reused directly in another search call.

## 8. Error Handling

A successful API call may still encounter filesystem errors.

For example:

- A directory cannot be opened.
- A file's attributes cannot be determined.
- A directory cannot be traversed.
- A file size cannot be retrieved.

These errors may increment `skipped_errors` without changing the final status to an error code.

Example:

```c
int status = ps_find_file(
    roots,
    root_count,
    "target.txt",
    &options,
    &results
);

if (status == PS_SUCCESS) {
    printf("Results: %zu\n", results.count);
    printf("Skipped errors: %zu\n", results.skipped_errors);
    printf("Truncated: %u\n", results.truncated);
}
```

## 9. Thread Safety and Callback Considerations

Each scan uses its own traversal state and result list.

Use separate result lists for independent concurrent searches. Do not concurrently modify the same options structure, result list, or callback user data without synchronization.

Logging callbacks should not throw exceptions and should avoid unsafe reentrant operations.

## 10. API Limitations

- Only regular files are returned.
- Directory search is not currently supported.
- Filename matching uses exact basename comparison.
- Wildcards and regular expressions are not supported.
- Case-insensitive matching is ASCII-only.
- Results are not guaranteed to be sorted.
- Filesystem errors are skipped rather than treated as fatal scan failures.
- `is_directory` is reserved and currently always zero.
