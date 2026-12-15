#include <PathScan.h>

/*
 * Check whether the dynamic library is loaded at runtime
 * macOS: DYLD_PRINT_LIBRARIES=1 ./pathscan_test_c_api
 */

static void logger(const ps_log_level level, const char* message, void* user_data) {
    std::printf(
        "[PathScan][%d] %s\n",
        static_cast<int>(level),
        message
    );
}

int main() {
    const char* roots[] = {
        #ifdef _WIN32
            "C:/Program Files",
            "C:/Program Files (x86)",
            "C:/Users",
            "C:/Windows"
        #elif __APPLE__
            "/Users/aguam/Documents",
            "/Users/aguam/Downloads",
            "/Users/aguam/Desktop",
            "/Users/aguam/Applications",
            "/Applications",
            "/System/Applications"
        #else
            "/opt",
            "/etc",
            "/root",
            "/var/lib/private",
            "/home/aguam"
        #endif
    };

    ps_options options;
    ps_init(&options);
    options.log_callback = logger;

    logger(PS_LOG_INFO, "Logger init test\n", nullptr);

    ps_result_list results;
    ps_result_list_init(&results);

    constexpr auto root_count = std::size(roots);

    const auto status = ps_find_file(
        roots,
        root_count,

        #ifdef _WIN32
            "main.cpp",
        #elif __APPLE__
        "app store",
        #else
            "dbus-python.h",
        #endif

        &options,
        &results
    );

    if (status != PS_SUCCESS) {
        std::printf("PathScan error: %d\n", status);
        ps_free(&results);
        return status;
    }

    for (size_t i = 0; i < results.count; ++i) {
        const auto& result = results.items[i];

        std::printf(
            "Path: %s\n"
            "Size: %llu bytes\n"
            "Executable: %u\n\n",
            result.path,
            static_cast<unsigned long long>(
                result.size_bytes
            ),
            result.is_executable
        );
    }

    std::printf(
        "Found: %zu\n"
        "Skipped: %zu\n"
        "Truncated: %u\n",
        results.count,
        results.skipped_errors,
        results.truncated
    );

    ps_free(&results);

    return 0;
}
