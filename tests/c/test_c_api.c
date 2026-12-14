#include <PathScan_C.h>
#include <stdio.h>

/*
 * Check whether the dynamic library is loaded at runtime
 * macOS: DYLD_PRINT_LIBRARIES=1 ./pathscan_test_c_api
 */

static void logger(const ps_log_level level, const char* message, void* user_data) {
    printf("[PathScan][%d] %s\n", (int)level, message);
}

int main(void) {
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

    logger(PS_LOG_INFO, "Logger init test\n", NULL);

    ps_result_list results;
    ps_result_list_init(&results);

    const size_t root_count = sizeof(roots) / sizeof(roots[0]);

    #ifdef _WIN32
        const char* search_name = "rcc.exe";
    #elif __APPLE__
        const char* search_name = "app store";
    #else
        const char* search_name = "dbus-python.h";
    #endif

    const ps_status status = ps_find_file(
        roots,
        root_count,
        search_name,
        &options,
        &results
    );

    if (status != PS_SUCCESS) {
        printf("PathScan error: %d\n", (int)status);
        ps_free(&results);
        return (int)status;
    }

    for (size_t i = 0; i < results.count; ++i) {
        const ps_result* result = &results.items[i];

        printf(
            "Path: %s\n"
            "Size: %llu bytes\n"
            "Executable: %u\n\n",
            result->path,
            (unsigned long long)result->size_bytes,
            (unsigned int)result->is_executable
        );
    }

    printf(
        "Found: %zu\n"
        "Skipped: %zu\n"
        "Truncated: %u\n",
        results.count,
        results.skipped_errors,
        (unsigned int)results.truncated
    );

    ps_free(&results);

    return 0;
}
