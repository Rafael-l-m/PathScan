#ifndef PATHSCAN_PATHSCAN_H
#define PATHSCAN_PATHSCAN_H

#include <PathScan_C.h>

#include <string>
#include <filesystem>
#include <cstdint>
#include <cstddef>

void log_message(const ps_options& opt, ps_log_level level, const char* format, ...);

std::string lower_ascii(const std::string& str);

std::string to_utf8(const std::filesystem::path& path);
std::filesystem::path from_utf8(const char* str);

bool name_equal(const std::string& name1, const std::string& name2, bool caseInsensitive = true);
bool hidden_name(const std::filesystem::path& path);
bool executable_file(const std::filesystem::path& path);

uint64_t file_size_safe(const std::filesystem::path& path, bool* failed = nullptr);
char* duplicate_string(const std::string& str);
void clear_output(ps_result_list* out);

static std::string directory_key(const std::filesystem::path& path, std::error_code& ec);
int scan(
    const char* const* roots,
    size_t root_count,
    const std::string& target,
    const ps_options& opt,
    bool force_executable,
    ps_result_list* output);

#endif //PATHSCAN_PATHSCAN_H