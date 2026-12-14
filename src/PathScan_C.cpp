#include <PathScan.h>
#include <PathScan_C.h>

#include <new>
#include <string>
#include <filesystem>

extern "C" {

    PATHSCAN_C_API void ps_init(ps_options* options) {
        if (!options) { return; }

        options->max_depth = 0;
        options->max_results = 0;
        options->include_hidden = 1;
        options->follow_symlinks = 0;
        options->executable_only = 0;
        options->case_insensitive = 1;
        options->log_callback = nullptr;
        options->log_user_data = nullptr;
    }

    PATHSCAN_C_API void ps_result_list_init(ps_result_list* results) {
        if (!results) { return; }

        results->items = nullptr;
        results->count = 0;
        results->skipped_errors = 0;
        results->truncated = 0;
    }

    PATHSCAN_C_API int ps_find_file(
        const char* const* roots,
        size_t root_count,
        const char* filename,
        const ps_options* opt,
        ps_result_list* output)
    {
        if (!roots || root_count == 0 || !filename || filename[0] == '\0' || !output) { return PS_ERROR_INVALID_ARGUMENT; }

        try {
            ps_options defaults;
            ps_init(&defaults);

            const auto& options = opt ? *opt : defaults;

            return scan(roots, root_count, filename,
                options, false, output);
        }
        catch (const std::bad_alloc&) {
            clear_output(output);
            return PS_ERROR_OUT_OF_MEMORY;
        }
        catch (...) {
            clear_output(output);
            return PS_ERROR_INTERNAL;
        }
    }

    PATHSCAN_C_API int ps_find_app(
        const char* const* roots,
        const size_t root_count,
        const char* app_name,
        const ps_options* opt,
        ps_result_list* output)
    {
        if (!roots || root_count == 0 || !app_name || app_name[0] == '\0' || !output) { return PS_ERROR_INVALID_ARGUMENT; }

        try {
            ps_options defaults;
            ps_init(&defaults);

            const auto& options = opt ? *opt : defaults;

            std::string name(app_name);

            #ifdef _WIN32
                if (from_utf8(name.c_str()).extension().empty()) { name += ".exe"; }
            #endif

            auto executable_options = options;
            executable_options.executable_only = 1;

            return scan(roots, root_count, name, executable_options, true, output);
        }
        catch (const std::bad_alloc&) {
            clear_output(output);
            return PS_ERROR_OUT_OF_MEMORY;
        }
        catch (...) {
            clear_output(output);
            return PS_ERROR_INTERNAL;
        }
    }

    PATHSCAN_C_API void ps_free(ps_result_list* results) { clear_output(results); }
}