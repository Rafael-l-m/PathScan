#ifndef PATHSCAN_PATHSCAN_C_H
#define PATHSCAN_PATHSCAN_C_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
    #if defined(PATHSCAN_BUILD)
        #define PATHSCAN_C_API __declspec(dllexport)
    #else
        #define PATHSCAN_C_API __declspec(dllimport)
    #endif
#else
    #if defined(__GNUC__) || defined(__clang__)
        #define PATHSCAN_C_API __attribute__((visibility("default")))
    #else
        #define PATHSCAN_C_API
    #endif
#endif

#ifdef __cplusplus
extern "C" {
#endif


    /* ========================================
     * Status Codes
     * ======================================== */

    typedef enum ps_status {
        PS_SUCCESS = 0,
        PS_ERROR_INVALID_ARGUMENT = 1,
        PS_ERROR_OUT_OF_MEMORY = 2,
        PS_ERROR_INTERNAL = 3
    } ps_status;


    /* ========================================
     * Logging
     * ======================================== */

    typedef enum ps_log_level {
        PS_LOG_DEBUG = 0,
        PS_LOG_INFO = 1,
        PS_LOG_WARN = 2,
        PS_LOG_ERROR = 3
    } ps_log_level;

    typedef void (*ps_log_callback) (
        ps_log_level level,
        const char* message,
        void* user_data
    );

    /* ========================================
     * Options
     * ======================================== */

    typedef struct ps_options {
        /*
         * 0 = unlimited.
         * 1 = scan one subdirectory level.
         * 2 = scan two subdirectory levels.
         */
        uint32_t max_depth;

        /*
         * 0 = unlimited.
         * When reached, scanning continues until another matching
         * result is found, so truncated is accurate.
         */
        uint64_t max_results;

        /*
         * 1 = include hidden entries.
         * 0 = exclude hidden entries.
         */
        uint32_t include_hidden;

        /*
         * 1 = follow directory symlinks.
         * 0 = do not follow directory symlinks.
         */
        uint32_t follow_symlinks;

        /*
         * 1 = return executable files only.
         * 0 = return all matching files.
         */
        uint32_t executable_only;

        /*
         * 1 = ASCII case-insensitive.
         * 0 = case-sensitive.
         * Default = 1.
         */
        uint32_t case_insensitive;

        /* Logging */
        ps_log_callback log_callback;
        void* log_user_data;
    } ps_options;


    /* ========================================
     * Results
     * ======================================== */

    typedef struct ps_result {
        /* UTF-8 absolute path; owned by result list */
        char* path;

        uint64_t size_bytes;

        /*
         * Reserved for future directory-search support.
         * Current always 0.
         */
        uint32_t is_directory;

        /*
         * 1 = executable according to platform-specific checks.
         * 0 = not executable.
         */
        uint32_t is_executable;
    } ps_result;

    typedef struct ps_result_list {
        ps_result* items;        /* Array owned by PathScan. */
        size_t count;
        size_t skipped_errors;
        /*
         * 1 = additional matching results existed.
         * 0 = results are complete.
         */
        uint32_t truncated;
    } ps_result_list;


    /* ========================================
     * API
     * ======================================== */

    /*
     * Initialize options to safe defaults.
     * Options must not be NULL.
     */
    PATHSCAN_C_API void ps_init(ps_options* options);

    /*
     * Initialize a new empty result list.
     *
     * IMPORTANT:
     * Only use on a fresh result list.
     * Do not call on a list that already owns memory.
     */
    PATHSCAN_C_API void ps_result_list_init(ps_result_list* results);

    /*
     * Find files whose basename matches filename.
     * roots: Array of UTF-8 directory paths.
     * root_count: Number of roots.
     * filename: Target filename.
     * options: NULL = default options.
     * output:
     *     Must be initialized with ps_result_list_init()
     *     or {0} before the call.
     * Returns ps_status.
     */
    PATHSCAN_C_API int ps_find_file(
        const char* const* roots,
        size_t root_count,
        const char* filename,
        const ps_options* options,
        ps_result_list* output
    );

    /*
     * Find an executable by executable filename.
     * Windows: Automatically appends .exe when no extension exists.
     * Linux/macOS: Matches the supplied basename.
     * macOS:
     *     Pass the actual executable name inside
     *     AppName.app/Contents/MacOS.
     */
    PATHSCAN_C_API int ps_find_app(
        const char* const* roots,
        size_t root_count,
        const char* app_name,
        const ps_options* options,
        ps_result_list* output
    );

    /*
     * Release all memory owned by a result list.
     * Safe on an empty initialized result list.
     * All fields are reset to zero.
     */
    PATHSCAN_C_API void ps_free(ps_result_list* results);

#ifdef __cplusplus
}
#endif

#endif //PATHSCAN_PATHSCAN_C_H