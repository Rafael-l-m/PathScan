# PathScan Platform Notes

This document describes platform-specific behavior and implementation details of PathScan.

PathScan uses C++17 `std::filesystem` for directory traversal and platform-specific APIs for selected file attributes.

## 1. Platform Support

| Platform | Directory Scanning | Executable Detection | Hidden Entry Detection |
|---|---|---|---|
| Windows | `std::filesystem` | File extension | File attributes and filename |
| Linux | `std::filesystem` | Execute permission | Filename |
| macOS | `std::filesystem` | Execute permission | Filename |

## 2. Executable Detection

Executable detection differs between Windows and Unix-like platforms.

### Windows

PathScan considers the following extensions executable:

- `.exe`
- `.com`
- `.bat`
- `.cmd`

Extension comparison is ASCII case-insensitive.

For example:

```text
application.exe
script.BAT
command.cmd
```

These files are considered executable by PathScan.

This is an extension-based classification, not a guarantee that Windows can successfully execute the file.

### Linux

PathScan uses the operating system execute permission check:

```cpp
access(path.c_str(), X_OK)
```

A file is considered executable when the current process has execute access to it.

### macOS

macOS uses the same execute permission check as Linux.

PathScan does not independently inspect application bundle metadata.

## 3. macOS Application Bundles

A macOS application bundle commonly has the following structure:

```text
Example.app/
└── Contents/
    ├── Info.plist
    ├── Resources/
    └── MacOS/
        └── Example
```

`ps_find_app()` matches executable filenames.

To locate an application executable, pass the actual executable name and include the application bundle's executable directory in the search roots.

Example:

```c
const char* roots[] = {
    "/Applications/Example.app/Contents/MacOS"
};

ps_options options;
ps_result_list results;

ps_init(&options);
ps_result_list_init(&results);

int status = ps_find_app(
    roots,
    1,
    "Example",
    &options,
    &results
);

ps_free(&results);
```

PathScan does not automatically discover application bundles or parse `Info.plist`.

## 4. Hidden Entries

### Unix-like Platforms

A file or directory is considered hidden when its basename begins with:

```text
.
```

Examples:

```text
.config
.local
.hidden_file
```

### Windows

PathScan considers an entry hidden if either:

- Its basename begins with `.`.
- Its Windows file attributes include `FILE_ATTRIBUTE_HIDDEN`.

### Filtering Behavior

Set:

```c
options.include_hidden = 0;
```

to exclude hidden entries.

When a hidden directory is excluded, its contents are not traversed.

## 5. Symbolic Links

PathScan does not follow directory symbolic links by default.

Enable symbolic link traversal with:

```c
options.follow_symlinks = 1;
```

When enabled, PathScan tracks visited directory identities using weak canonical paths to prevent recursive directory cycles.

This protection is based on canonicalized path identities and should not be treated as a universal guarantee against every possible filesystem alias or mount configuration.

## 6. UTF-8 Paths

PathScan accepts UTF-8 directory roots and filename arguments.

Returned paths are also represented as UTF-8 strings.

Example:

```c
const char* roots[] = {
    "/home/user/文档",
    "/home/user/应用程序"
};
```

The returned `ps_result.path` values are UTF-8 absolute paths.

On Windows, PathScan uses wide-character filesystem paths internally.

On platforms with `char8_t` support, explicit conversions are used between UTF-8 strings and filesystem paths.

## 7. Filename Matching

PathScan matches file basenames.

For example, searching for:

```text
example.txt
```

can match:

```text
/root/a/example.txt
/root/b/example.txt
/root/c/subdirectory/example.txt
```

Matching behavior is controlled by:

```c
options.case_insensitive = 1;
```

When enabled, ASCII uppercase and lowercase letters are treated as equivalent.

When disabled, matching is case-sensitive.

PathScan does not currently support:

- Wildcard patterns.
- Regular expressions.
- Full Unicode case folding.
- Extension-based filtering independent of the filename.

## 8. File Size

File sizes are retrieved through:

```cpp
std::filesystem::file_size()
```

The returned value is stored in:

```c
uint64_t size_bytes;
```

If the file size cannot be retrieved, PathScan records the size as zero and increments `skipped_errors`.

Therefore, a zero file size does not necessarily mean the file is empty.

## 9. Directory Traversal Depth

PathScan uses recursive directory iteration.

The root directory is not counted as a subdirectory level.

| `max_depth` | Traversal |
|---:|---|
| `0` | Unlimited |
| `1` | Root and direct child directories |
| `2` | Root and two subdirectory levels |
| `3` | Root and three subdirectory levels |

Example:

```c
options.max_depth = 2;
```

## 10. Filesystem Errors

PathScan attempts to continue scanning when individual filesystem operations fail.

Examples include:

- Permission denied.
- Directory traversal failure.
- File metadata access failure.
- File size retrieval failure.
- Invalid or inaccessible search roots.

These errors may increment:

```c
results.skipped_errors
```

A successful search status does not mean every filesystem entry was accessible.

Invalid required API arguments are handled separately through `PS_ERROR_INVALID_ARGUMENT`.

## 11. Result Ordering

PathScan does not guarantee result ordering.

The order of returned files depends on filesystem directory iteration behavior.

Applications requiring deterministic ordering should sort the results after scanning.

## 12. Current Limitations

The current implementation has the following limitations:

- Only regular files are returned.
- Directory search is not implemented.
- Filename matching is based on exact basenames.
- Case-insensitive comparison is ASCII-only.
- Wildcards and regular expressions are not supported.
- Results are not guaranteed to be sorted.
- Symbolic link traversal is disabled by default.
- macOS application bundles are not automatically discovered.
- Windows executable detection is extension-based.
