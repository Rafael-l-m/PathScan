import ctypes
import platform
from pathlib import Path
from ctypes import (
    Structure,
    POINTER,
    CFUNCTYPE,
    c_int,
    c_uint32,
    c_uint64,
    c_size_t,
    c_char_p,
    c_void_p,
)


# ============================================================
# 1. Dynamic Library Loading
# ============================================================

SYSTEM = platform.system()
BASE_DIR = Path(__file__).resolve().parent

if SYSTEM == "Windows":
    LIBRARY_NAMES = ["PathScan.dll"]

elif SYSTEM == "Darwin":
    LIBRARY_NAMES = [
        "libPathScan.dylib",
        "libPathScan.1.dylib",
        "libPathScan.1.0.0.dylib",
    ]

else:
    LIBRARY_NAMES = [
        "libPathScan.so",
        "libPathScan.so.1",
        "libPathScan.so.1.0.0",
    ]


def load_library():
    for name in LIBRARY_NAMES:
        path = BASE_DIR / name

        if path.exists():
            return ctypes.CDLL(str(path))

    raise FileNotFoundError(
        f"PathScan dynamic library not found in {BASE_DIR}\n"
        f"Expected one of: {LIBRARY_NAMES}"
    )


#lib = load_library()
lib = ctypes.CDLL(str("../../cmake-build-debug/libPathScan.dylib"))    # macOS
# lib = ctypes.CDLL(str("../../cmake-build-debug/libPathScan.so"))     # Linux
# lib = ctypes.CDLL(str("../../cmake-build-debug/libPathScan.dll"))    # Windows


# ============================================================
# 2. C Enum Definitions
# ============================================================

PS_SUCCESS = 0
PS_ERROR_INVALID_ARGUMENT = 1
PS_ERROR_OUT_OF_MEMORY = 2
PS_ERROR_INTERNAL = 3

PS_LOG_DEBUG = 0
PS_LOG_INFO = 1
PS_LOG_WARN = 2
PS_LOG_ERROR = 3


# ============================================================
# 3. Logger Callback
# ============================================================

# C:
# typedef void (*ps_log_callback)(
#     ps_log_level level,
#     const char* message,
#     void* user_data
# );

LOG_CALLBACK = CFUNCTYPE(
    None,
    c_int,
    c_char_p,
    c_void_p,
)


def logger(level, message, user_data):
    text = (
        message.decode("utf-8", errors="replace")
        if message
        else ""
    )

    print(f"[PathScan][{level}] {text}")


# IMPORTANT:
# Keep a global reference to prevent Python GC
# from collecting the callback while C is using it.

logger_callback = LOG_CALLBACK(logger)


# ============================================================
# 4. C Structure Definitions
# ============================================================

class PSOptions(Structure):
    _fields_ = [
        ("max_depth", c_uint32),
        ("max_results", c_uint64),

        ("include_hidden", c_uint32),
        ("follow_symlinks", c_uint32),
        ("executable_only", c_uint32),
        ("case_insensitive", c_uint32),

        ("log_callback", LOG_CALLBACK),
        ("log_user_data", c_void_p),
    ]


class PSResult(Structure):
    _fields_ = [
        ("path", c_char_p),
        ("size_bytes", c_uint64),
        ("is_directory", c_uint32),
        ("is_executable", c_uint32),
    ]


class PSResultList(Structure):
    _fields_ = [
        ("items", POINTER(PSResult)),
        ("count", c_size_t),
        ("skipped_errors", c_size_t),
        ("truncated", c_uint32),
    ]


# ============================================================
# 5. Function Signatures
# ============================================================

# void ps_init(ps_options* options);

lib.ps_init.argtypes = [POINTER(PSOptions)]
lib.ps_init.restype = None


# void ps_result_list_init(ps_result_list* results);

lib.ps_result_list_init.argtypes = [
    POINTER(PSResultList)
]
lib.ps_result_list_init.restype = None


# int ps_find_file(
#     const char* const* roots,
#     size_t root_count,
#     const char* filename,
#     const ps_options* options,
#     ps_result_list* output
# );

lib.ps_find_file.argtypes = [
    POINTER(c_char_p),
    c_size_t,
    c_char_p,
    POINTER(PSOptions),
    POINTER(PSResultList),
]
lib.ps_find_file.restype = c_int


# int ps_find_app(...);

lib.ps_find_app.argtypes = [
    POINTER(c_char_p),
    c_size_t,
    c_char_p,
    POINTER(PSOptions),
    POINTER(PSResultList),
]
lib.ps_find_app.restype = c_int


# void ps_free(ps_result_list* results);

lib.ps_free.argtypes = [
    POINTER(PSResultList)
]
lib.ps_free.restype = None


# ============================================================
# 6. Platform Root Directories
# ============================================================

def get_roots():
    if SYSTEM == "Windows":
        roots = [
            "C:/Program Files",
            "C:/Program Files (x86)",
            "C:/Users",
            "C:/Windows"
        ]

    elif SYSTEM == "Darwin":
        home = Path.home()

        roots = [
            str(home / "Documents"),
            str(home / "Downloads"),
            str(home / "Desktop"),
            str(home / "Applications"),
            "/Applications",
            "/System/Applications"
        ]

    else:
        roots = [
            "/opt",
            "/etc",
            "/root",
            "/var/lib/private",
            "/home/aguam"
        ]

    # Only use directories that currently exist.
    return [
        str(Path(root))
        for root in roots
        if Path(root).is_dir()
    ]


# ============================================================
# 7. PathScan Search
# ============================================================

def find_files(
        roots=None,
        search_name=None,
        executable_only=False,
        max_depth=0,
        max_results=0,
):

    if roots is None:
        roots = get_roots()

    if not roots:
        raise ValueError("No valid search directories.")

    # Convert Python strings to UTF-8 C strings.
    encoded_roots = [
        root.encode("utf-8")
        for root in roots
    ]

    root_array = (
            c_char_p * len(encoded_roots)
    )(*encoded_roots)

    # Convert filename.
    encoded_name = (
        search_name.encode("utf-8")
        if search_name is not None
        else None
    )

    # Initialize options.
    options = PSOptions()
    lib.ps_init(ctypes.byref(options))

    # Configure options.
    options.log_callback = logger_callback
    options.executable_only = int(executable_only)
    options.max_depth = max_depth
    options.max_results = max_results

    # Initialize results.
    results = PSResultList()
    lib.ps_result_list_init(ctypes.byref(results))

    try:
        # Execute search.
        status = lib.ps_find_file(
            root_array,
            len(encoded_roots),
            encoded_name,
            ctypes.byref(options),
            ctypes.byref(results),
        )

        if status != PS_SUCCESS:
            raise RuntimeError(
                f"PathScan error: {status}"
            )

        # Convert C results into Python objects.
        output = []

        for i in range(results.count):

            result = results.items[i]

            path = (
                result.path.decode(
                    "utf-8",
                    errors="replace"
                )
                if result.path
                else ""
            )

            output.append({
                "path": path,
                "size_bytes": result.size_bytes,
                "is_directory": bool(
                    result.is_directory
                ),
                "is_executable": bool(
                    result.is_executable
                ),
            })

        metadata = {
            "count": results.count,
            "skipped_errors": results.skipped_errors,
            "truncated": bool(results.truncated),
        }

        return output, metadata

    finally:
        # Always release memory allocated by PathScan.
        lib.ps_free(ctypes.byref(results))


# ============================================================
# 8. Find Application
# ============================================================

def find_app(
        app_name,
        roots=None,
):

    if roots is None:
        roots = get_roots()

    encoded_roots = [
        root.encode("utf-8")
        for root in roots
    ]

    root_array = (
            c_char_p * len(encoded_roots)
    )(*encoded_roots)

    options = PSOptions()
    lib.ps_init(ctypes.byref(options))

    options.log_callback = logger_callback

    results = PSResultList()
    lib.ps_result_list_init(ctypes.byref(results))

    try:
        status = lib.ps_find_app(
            root_array,
            len(encoded_roots),
            app_name.encode("utf-8"),
            ctypes.byref(options),
            ctypes.byref(results),
        )

        if status != PS_SUCCESS:
            raise RuntimeError(
                f"PathScan error: {status}"
            )

        output = []

        for i in range(results.count):

            result = results.items[i]

            output.append({
                "path": result.path.decode(
                    "utf-8",
                    errors="replace"
                ),
                "size_bytes": result.size_bytes,
                "is_executable": bool(
                    result.is_executable
                ),
            })

        return output

    finally:
        lib.ps_free(ctypes.byref(results))


# ============================================================
# 9. Main
# ============================================================

if __name__ == "__main__":

    print("PathScan Python API Test")
    print("========================")

    print(f"Platform: {SYSTEM}")
    print(f"Library: {BASE_DIR}")

    print("\nLogger init test")

    logger(
        PS_LOG_INFO,
        b"Logger init test",
        None
    )

    # Same search behavior as your original C example.
    if SYSTEM == "Windows":
        search_name = "main.cpp"

    elif SYSTEM == "Darwin":
        search_name = "app store"

    else:
        search_name = "dbus-python.h"

    print("\nSearching files...\n")

    try:
        results, metadata = find_files(
            search_name=search_name,
        )

        for result in results:

            print(f"Path: {result['path']}")
            print(
                f"Size: {result['size_bytes']} bytes"
            )
            print(
                f"Executable: "
                f"{int(result['is_executable'])}\n"
            )

        print(f"Found: {metadata['count']}")
        print(
            f"Skipped: {metadata['skipped_errors']}"
        )
        print(
            f"Truncated: {int(metadata['truncated'])}"
        )

    except Exception as error:
        print(f"PathScan error: {error}")