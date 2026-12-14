#include <PathScan.h>

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
    #define NOMINMAX
    #include <windows.h>
    #include <io.h>
#else
    #include <unistd.h>
#endif


/* ========================================
 * Logging
 * ======================================== */

void log_message(const ps_options& opt, const ps_log_level level, const char* format, ...) {
    if (!opt.log_callback) { return; }

    va_list args;
    va_start(args, format);

    va_list copy;
    va_copy(copy, args);

    const auto size = std::vsnprintf(nullptr, 0, format, args);

    va_end(args);

    if (size < 0) {
        va_end(copy);
        return;
    }

    std::vector<char> buffer;

    try {
        buffer.resize(static_cast<size_t>(size) + 1);

        std::vsnprintf(
            buffer.data(),
            buffer.size(),
            format,
            copy
        );
    }
    catch (...) {
        va_end(copy);
        throw;
    }

    va_end(copy);

    // Callback must not throw exceptions.
    opt.log_callback(
        level,
        buffer.data(),
        opt.log_user_data
    );
}


/* ========================================
 * String Comparison
 * ======================================== */

std::string lower_ascii(const std::string& str) {
    auto result = str;

    for (auto& c : result) {

        const auto value = static_cast<unsigned char>(c);

        if (value >= 'A' && value <= 'Z') {

            c = static_cast<char>(
                value + ('a' - 'A')
            );
        }
    }

    return result;
}


/* ========================================
 * UTF-8
 * ======================================== */

std::string to_utf8(const std::filesystem::path& path) {
    #if defined(__cpp_char8_t)
        const auto value = path.u8string();
        return std::string(reinterpret_cast<const char*>(value.data()), value.size());
    #else
        return path.u8string();
    #endif
}

std::filesystem::path from_utf8(const char* str) {
    if (!str) { return {}; }

    #if defined(__cpp_char8_t)
        std::u8string value;

        while (*str) {
            value.push_back(static_cast<char8_t>(static_cast<unsigned char>(*str)));
            ++str;
        }

        return std::filesystem::path(value);
    #else
        return std::filesystem::u8path(str);
    #endif
}

bool name_equal(const std::string& name1, const std::string& name2, const bool caseInsensitive) {
    if (!caseInsensitive) { return name1 == name2; }
    return lower_ascii(name1) == lower_ascii(name2);
}


/* ========================================
 * File Attributes
 * ======================================== */

bool hidden_name(const std::filesystem::path& path) {
    // Unix-style hidden entries
    const auto name = to_utf8(path.filename());

    if (!name.empty() && name[0] == u8'.') { return true; }

    #ifdef _WIN32
        const DWORD attr = ::GetFileAttributesW(path.c_str());

        if (attr != INVALID_FILE_ATTRIBUTES) {
            if (attr & FILE_ATTRIBUTE_HIDDEN) { return true; }
        }
    #endif

    return false;
}

bool executable_file(const std::filesystem::path& path) {
    #ifdef _WIN32
        const auto ext = lower_ascii(to_utf8(path.extension()));
        return ext == ".exe" || ext == ".com" || ext == ".bat" || ext == ".cmd";
    #else
        return ::access(path.c_str(), X_OK) == 0;
    #endif
}

uint64_t file_size_safe(const std::filesystem::path& path, bool* failed) {
    std::error_code ec;

    const auto size = std::filesystem::file_size(path, ec);

    if (failed) { *failed = static_cast<bool>(ec); }

    return ec ? 0 : static_cast<uint64_t>(size);
}


/* ========================================
 * Memory Management
 * ======================================== */

char* duplicate_string(const std::string& str) {
    if (str.size() == std::numeric_limits<size_t>::max()) { return nullptr; }

    auto* out = static_cast<char*>(std::malloc(str.size() + 1));
    if (!out) { return nullptr; }

    std::memcpy(out, str.c_str(), str.size() + 1);
    return out;
}

void clear_output(ps_result_list* out) {
    if (!out) { return; }

    if (out->items) {
        for (size_t i = 0; i < out->count; ++i) {
            std::free(out->items[i].path);
        }
        std::free(out->items);
    }

    out->items = nullptr;
    out->count = 0;
    out->skipped_errors = 0;
    out->truncated = 0;
}


/* ========================================
 * Internal Result
 * ======================================== */

namespace {
    struct scan_result {
        std::string path;
        uint64_t size_bytes;
        uint32_t is_executable;
    };
}


/* ========================================
 * Directory Identity
 * ======================================== */

static std::string directory_key(const std::filesystem::path& path, std::error_code& ec) {
    const auto canonical = std::filesystem::weakly_canonical(path, ec);
    if (ec) { return {}; }
    return to_utf8(canonical);
}


/* ========================================
 * Scan
 * ======================================== */

int scan(
    const char* const* roots,
    size_t root_count,
    const std::string& target,
    const ps_options& opt,
    bool force_executable,
    ps_result_list* output)
{
    if (!roots || root_count == 0 || target.empty() || !output) { return PS_ERROR_INVALID_ARGUMENT; }

    clear_output(output);

    std::vector<scan_result> found;
    std::unordered_set<std::string> visited_directories;

    const auto dir_options = opt.follow_symlinks
        ? std::filesystem::directory_options::follow_directory_symlink
        : std::filesystem::directory_options::none;

    for (size_t r = 0; r < root_count; ++r) {
        if (!roots[r] || roots[r][0] == '\0') { continue; }

        std::error_code ec;

        auto root = std::filesystem::absolute(from_utf8(roots[r]), ec);

        if (ec ||
            !std::filesystem::is_directory(root, ec) ||
            ec)
        {
            log_message(
                opt,
                PS_LOG_ERROR,
                "Invalid directory: %s : %s",
                roots[r],
                ec.message().c_str()
            );

            ++output->skipped_errors;
            continue;
        }

        /* Track visited directories when symlink following is enabled, preventing recursive cycles. */
        if (opt.follow_symlinks) {
            std::error_code key_ec;

            const auto key = directory_key(root, key_ec);

            if (key_ec || key.empty()) {
                ++output->skipped_errors;
                continue;
            }

            visited_directories.insert(key);
        }

        std::filesystem::recursive_directory_iterator it(root, dir_options, ec);
        const std::filesystem::recursive_directory_iterator end;

        if (ec) {
            log_message(
                opt,
                PS_LOG_ERROR,
                "Cannot open directory: %s : %s",
                roots[r],
                ec.message().c_str()
            );

            ++output->skipped_errors;
            continue;
        }

        while (it != end) {
            const std::filesystem::directory_entry entry = *it;
            const std::filesystem::path& path = entry.path();

            std::error_code type_ec;

            const auto is_directory = entry.is_directory(type_ec);

            if (type_ec) {
                ++output->skipped_errors;
                log_message(
                    opt,
                    PS_LOG_WARN,
                    "Cannot determine entry type: %s",
                    type_ec.message().c_str()
                );
            }

            if (!opt.include_hidden && hidden_name(path)) {
                if (is_directory) { it.disable_recursion_pending(); }

                it.increment(ec);

                if (ec) {
                    log_message(
                    opt,
                    PS_LOG_WARN,
                    "Scan error: %s",
                    ec.message().c_str()
                );

                    ++output->skipped_errors;
                    ec.clear();
                }
                continue;
            }

            /*
             * Maximum depth.
             * depth() = 0 means root's direct children.
             * max_depth = 1 allows one subdirectory level.
             */
            if (opt.max_depth != 0 && static_cast<uint32_t>(it.depth()) >= opt.max_depth) {
                if (is_directory) {
                    it.disable_recursion_pending();
                }
            }

            /*
             * Prevent directory symlink cycles.
             */
            if (opt.follow_symlinks && is_directory) {
                std::error_code key_ec;

                const auto key = directory_key(path, key_ec);

                if (key_ec || key.empty()) {
                    ++output->skipped_errors;
                    it.disable_recursion_pending();
                }

                else if (!visited_directories.insert(key).second) {
                    it.disable_recursion_pending();
                }
            }

            /*
             * Match regular files only.
             */
            std::error_code regular_ec;
            const auto regular = entry.is_regular_file(regular_ec);

            if (regular_ec) { ++output->skipped_errors; }

            if (regular && name_equal(to_utf8(path.filename()), target, opt.case_insensitive)) {
                const auto is_exec = executable_file(path);

                if ((!force_executable && !opt.executable_only) || is_exec) {

                    /*
                     * Do not remove the last valid result.
                     * Only mark truncated when an additional
                     * matching result actually exists.
                     */
                    if (opt.max_results != 0 && found.size() >= opt.max_results) {
                        output->truncated = 1;
                        break;
                    }

                    std::error_code abs_ec;

                    const auto absolute_path = std::filesystem::absolute(path,abs_ec);

                    const auto path_text = to_utf8(abs_ec ? path : absolute_path);

                    bool size_failed = false;

                    const auto size = file_size_safe(path,&size_failed);

                    if (size_failed) {
                        ++output->skipped_errors;
                    }

                    found.push_back(scan_result{
                        path_text,
                        size,
                        is_exec ? 1u : 0u
                    });
                }
            }

            /*
             * Advance iterator.
             */
            it.increment(ec);
            if (ec) {
                ++output->skipped_errors;

                log_message(
                    opt,
                    PS_LOG_WARN,
                    "Scan error: %s",
                    ec.message().c_str()
                );

                ec.clear();
            }
        }

        if (output->truncated) { break; }
    }

    /* ========================================
     * Allocate Results
     * ======================================== */
    if (found.empty()) { return PS_SUCCESS; }

    if (found.size() > std::numeric_limits<size_t>::max() / sizeof(ps_result)) { return PS_ERROR_OUT_OF_MEMORY; }

    output->items = static_cast<ps_result *>(std::calloc(found.size(), sizeof(ps_result)));

    if (!output->items) {
        clear_output(output);
        return PS_ERROR_OUT_OF_MEMORY;
    }

    for (const auto& item : found) {
        auto* path = duplicate_string(item.path);

        if (!path) {
            clear_output(output);
            return PS_ERROR_OUT_OF_MEMORY;
        }

        output->items[output->count++] = ps_result{
            path,
            item.size_bytes,
            0,
            item.is_executable
        };
    }

    return PS_SUCCESS;
}