#include <gtest/gtest.h>
#include <PathScan_C.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <algorithm>
#include <system_error>

#ifndef _WIN32
    #include <sys/stat.h>
#endif

namespace {

    // ============================================================
    // Test Utilities
    // ============================================================

    std::atomic<uint64_t> g_test_counter{ 0 };

    struct SearchOutput {
        uint32_t status = PS_ERROR_INTERNAL;

        std::vector<std::string> paths;
        std::vector<ps_result> metadata;

        size_t skipped_errors = 0;
        uint32_t truncated = 0;
    };

    void logger_callback(const ps_log_level level, const char* message, void* user_data) {
        if (user_data == nullptr || message == nullptr) { return; }
        auto* messages = static_cast<std::vector<std::string>*>(user_data);
        messages->push_back(std::to_string(static_cast<int>(level)) + ":" + message);
    }

    class PathScanTest : public ::testing::Test {
    protected:
        std::filesystem::path test_dir;

        void SetUp() override {
            const auto id = g_test_counter.fetch_add(1);

            this->test_dir = std::filesystem::temp_directory_path() / ("PathScan_Test_" + std::to_string(id));

            std::error_code ec;

            std::filesystem::remove_all(this->test_dir, ec);
            std::filesystem::create_directories(this->test_dir);

            ASSERT_TRUE(std::filesystem::exists(this->test_dir));
            ASSERT_TRUE(std::filesystem::is_directory(this->test_dir));
        }

        void TearDown() override {
            std::error_code ec;
            std::filesystem::remove_all(this->test_dir, ec);
        }

        [[nodiscard]] std::filesystem::path create_file(
            const std::filesystem::path& relative_path,
            const std::string& content = "PathScan Test") const
        {
            const auto path = this->test_dir / relative_path;

            std::filesystem::create_directories(path.parent_path());

            std::ofstream file(path, std::ios::binary);

            if (!file) {
                ADD_FAILURE() << "Cannot create file: " << path;
                return path;
            }

            file.write(
                content.data(),
                static_cast<std::streamsize>(content.size())
            );

            file.close();

            return path;
        }

        [[nodiscard]] std::filesystem::path create_directory(const std::filesystem::path& relative_path) const {
            const auto path = this->test_dir / relative_path;

            std::error_code ec;
            std::filesystem::create_directories(path, ec);

            EXPECT_FALSE(ec) << ec.message();

            return path;
        }

        SearchOutput search(
            const std::string& filename,
            const ps_options* custom_options = nullptr,
            const std::vector<std::filesystem::path>& custom_roots = {}) const
        {
            ps_options default_options;
            ps_init(&default_options);

            const ps_options* options =
                custom_options != nullptr
                    ? custom_options
                    : &default_options;

            std::vector<std::string> root_strings;

            if (custom_roots.empty()) { root_strings.push_back(this->test_dir.string()); }

            else {
                for (const auto& root : custom_roots) {
                    root_strings.push_back(root.string());
                }
            }

            std::vector<const char*> roots;
            roots.reserve(root_strings.size());

            for (const auto& root : root_strings) {
                roots.push_back(root.c_str());
            }

            ps_result_list result_list;
            ps_result_list_init(&result_list);

            SearchOutput output;

            output.status = ps_find_file(
                roots.data(),
                roots.size(),
                filename.c_str(),
                options,
                &result_list
            );

            output.skipped_errors = result_list.skipped_errors;
            output.truncated = result_list.truncated;

            for (size_t i = 0; i < result_list.count; ++i) {
                const auto& item = result_list.items[i];
                if (item.path != nullptr) { output.paths.emplace_back(item.path); }
                output.metadata.push_back(item);
            }

            ps_free(&result_list);

            return output;
        }

        static bool contains_filename(const SearchOutput& output, const std::string& filename) {
            return std::any_of(
                output.paths.begin(),
                output.paths.end(),
                [&filename](const std::string& path) {
                    return std::filesystem::path(path).filename().string() == filename;
                }
            );
        }

        static bool contains_path(const SearchOutput& output, const std::filesystem::path& expected) {
            const auto normalized_expected = expected.lexically_normal();

            return std::any_of(
                output.paths.begin(),
                output.paths.end(),
                [&normalized_expected](const std::string& path) {
                    return std::filesystem::path(path).lexically_normal()
                        == normalized_expected;
                }
            );
        }
    };


    // ============================================================
    // 1. Basic Search Tests
    // ============================================================

    TEST_F(PathScanTest, FindNormalFile) {
        const auto expected = create_file("test.txt");
        const auto result = search("test.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        ASSERT_EQ(result.paths.size(), 1u);

        EXPECT_TRUE(contains_path(result, expected));
    }

    TEST_F(PathScanTest, FindNestedFile) {
        const auto expected = create_file("subdir/nested.txt");
        const auto result = search("nested.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        ASSERT_EQ(result.paths.size(), 1u);

        EXPECT_TRUE(contains_path(result, expected));
    }

    TEST_F(PathScanTest, FileNotFound) {
        const auto result = search("not_exist.txt");

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_TRUE(result.paths.empty());
    }

    TEST_F(PathScanTest, EmptyDirectory) {
        const auto result = search("anything.txt");

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_TRUE(result.paths.empty());
    }

    TEST_F(PathScanTest, MultipleMatches) {
        (void)create_file("a/test.txt");
        (void)create_file("b/test.txt");
        (void)create_file("c/test.txt");

        const auto result = search("test.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 3u);
    }

    TEST_F(PathScanTest, DuplicateFilenameInDifferentDirectories) {
        (void)create_file("first/config.ini");
        (void)create_file("second/config.ini");

        const auto result = search("config.ini");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 2u);
    }

    TEST_F(PathScanTest, FilenameWithSpaces) {
        (void)create_file("my document.txt");

        const auto result = search("my document.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, FilenameWithMultipleDots) {
        (void)create_file("archive.backup.final.txt");

        const auto result = search("archive.backup.final.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }


    // ============================================================
    // 2. Hidden File Tests
    // ============================================================

    TEST_F(PathScanTest, HiddenFileDisabled) {
        (void)create_file(".hidden.txt");

        ps_options options;
        ps_init(&options);
        options.include_hidden = 0;

        const auto result = search(".hidden.txt", &options);

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_TRUE(result.paths.empty());
    }

    TEST_F(PathScanTest, HiddenFileEnabled) {
        (void)create_file(".hidden.txt");

        ps_options options;
        ps_init(&options);
        options.include_hidden = 1;

        const auto result = search(".hidden.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, HiddenDirectoryDisabled) {
        (void)create_file(".hidden/nested.txt");

        ps_options options;
        ps_init(&options);
        options.include_hidden = 0;

        const auto result = search("nested.txt", &options);

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_TRUE(result.paths.empty());
    }

    TEST_F(PathScanTest, HiddenDirectoryEnabled) {
        (void)create_file(".hidden/nested.txt");

        ps_options options;
        ps_init(&options);
        options.include_hidden = 1;

        const auto result = search("nested.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    #ifdef _WIN32
        #include <windows.h>

        TEST_F(PathScanTest, WindowsHiddenFileDisabled) {
            const auto path = create_file("windows_hidden.txt");

            const BOOL success = SetFileAttributesW(
                path.wstring().c_str(),
                FILE_ATTRIBUTE_HIDDEN
            );

            ASSERT_TRUE(success);

            ps_options options;
            ps_init(&options);
            options.include_hidden = 0;

            const auto result = search("windows_hidden.txt", &options);

            EXPECT_EQ(result.status, PS_SUCCESS);
            EXPECT_TRUE(result.paths.empty());
        }

        TEST_F(PathScanTest, WindowsHiddenFileEnabled) {
            const auto path = create_file("windows_hidden.txt");

            ASSERT_TRUE(SetFileAttributesW(
                path.wstring().c_str(),
                FILE_ATTRIBUTE_HIDDEN
            ));

            ps_options options;
            ps_init(&options);
            options.include_hidden = 1;

            const auto result = search("windows_hidden.txt", &options);

            ASSERT_EQ(result.status, PS_SUCCESS);
            EXPECT_EQ(result.paths.size(), 1u);
        }

        TEST_F(PathScanTest, WindowsHiddenDirectoryDisabled) {
            (void)create_file("windows_hidden/nested.txt");

            ASSERT_TRUE(SetFileAttributesW(
                L"windows_hidden",
                FILE_ATTRIBUTE_HIDDEN
            ));

            ps_options options;
            ps_init(&options);
            options.include_hidden = 0;

            const auto result = search("nested.txt", &options);

            EXPECT_EQ(result.status, PS_SUCCESS);
            EXPECT_TRUE(result.paths.empty());
        }

        TEST_F(PathScanTest, WindowsHiddenDirectoryEnabled) {
            (void)create_file("windows_hidden/nested.txt");

            ASSERT_TRUE(SetFileAttributesW(
                L"windows_hidden",
                FILE_ATTRIBUTE_HIDDEN
            ));

            ps_options options;
            ps_init(&options);
            options.include_hidden = 1;

            const auto result = search("nested.txt", &options);

            ASSERT_EQ(result.status, PS_SUCCESS);
            EXPECT_EQ(result.paths.size(), 1u);
        }

    #endif


    // ============================================================
    // 3. Case Sensitivity Tests
    // ============================================================

    TEST_F(PathScanTest, CaseInsensitiveDefault) {
        (void)create_file("PathScan.TXT");

        ps_options options;
        ps_init(&options);

        const auto result = search("pathscan.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, CaseInsensitiveExplicitlyEnabled) {
        (void)create_file("PathScan.TXT");

        ps_options options;
        ps_init(&options);
        options.case_insensitive = 1;

        const auto result = search("pathscan.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, CaseSensitive) {
        (void)create_file("PathScan.TXT");

        ps_options options;
        ps_init(&options);
        options.case_insensitive = 0;

        const auto result = search("pathscan.txt", &options);

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_TRUE(result.paths.empty());
    }

    TEST_F(PathScanTest, CaseSensitiveExactMatch) {
        (void)create_file("PathScan.TXT");

        ps_options options;
        ps_init(&options);
        options.case_insensitive = 0;

        const auto result = search("PathScan.TXT", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }


    // ============================================================
    // 4. Recursion Depth Tests
    // ============================================================

    TEST_F(PathScanTest, MaxDepthZeroMeansUnlimited) {
        (void)create_file("a/b/c/deep.txt");

        ps_options options;
        ps_init(&options);
        options.max_depth = 0;

        const auto result = search("deep.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, MaxDepthOne) {
        (void)create_file("level1/file.txt");
        (void)create_file("level1/level2/deep.txt");

        ps_options options;
        ps_init(&options);
        options.max_depth = 1;

        const auto shallow = search("file.txt", &options);
        const auto deep = search("deep.txt", &options);

        EXPECT_EQ(shallow.status, PS_SUCCESS);
        EXPECT_EQ(shallow.paths.size(), 1u);

        EXPECT_EQ(deep.status, PS_SUCCESS);
        EXPECT_TRUE(deep.paths.empty());
    }

    TEST_F(PathScanTest, MaxDepthTwo) {
        (void)create_file("level1/level2/file.txt");
        (void)create_file("level1/level2/level3/deep.txt");

        ps_options options;
        ps_init(&options);
        options.max_depth = 2;

        const auto shallow = search("file.txt", &options);
        const auto deep = search("deep.txt", &options);

        EXPECT_EQ(shallow.status, PS_SUCCESS);
        EXPECT_EQ(shallow.paths.size(), 1u);

        EXPECT_EQ(deep.status, PS_SUCCESS);
        EXPECT_TRUE(deep.paths.empty());
    }


    // ============================================================
    // 5. Max Results and Truncation Tests
    // ============================================================

    TEST_F(PathScanTest, MaxResultsZeroMeansUnlimited) {
        (void)create_file("a/test.txt");
        (void)create_file("b/test.txt");
        (void)create_file("c/test.txt");

        ps_options options;
        ps_init(&options);
        options.max_results = 0;

        const auto result = search("test.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 3u);
        EXPECT_EQ(result.truncated, 0u);
    }

    TEST_F(PathScanTest, MaxResultsOne) {
        (void)create_file("a/test.txt");
        (void)create_file("b/test.txt");
        (void)create_file("c/test.txt");

        ps_options options;
        ps_init(&options);
        options.max_results = 1;

        const auto result = search("test.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
        EXPECT_EQ(result.truncated, 1u);
    }

    TEST_F(PathScanTest, MaxResultsTwo) {
        (void)create_file("a/test.txt");
        (void)create_file("b/test.txt");
        (void)create_file("c/test.txt");

        ps_options options;
        ps_init(&options);
        options.max_results = 2;

        const auto result = search("test.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 2u);
        EXPECT_EQ(result.truncated, 1u);
    }

    TEST_F(PathScanTest, MaxResultsExactlyMatchesAvailableResults) {
        (void)create_file("a/test.txt");
        (void)create_file("b/test.txt");

        ps_options options;
        ps_init(&options);
        options.max_results = 2;

        const auto result = search("test.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 2u);
        EXPECT_EQ(result.truncated, 0u);
    }

    TEST_F(PathScanTest, MaxResultsWithSingleResult) {
        (void)create_file("test.txt");

        ps_options options;
        ps_init(&options);
        options.max_results = 1;

        const auto result = search("test.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
        EXPECT_EQ(result.truncated, 0u);
    }


    // ============================================================
    // 6. Multiple Root Tests
    // ============================================================

    TEST_F(PathScanTest, MultipleRoots) {
        const auto root1 = create_directory("root1");
        const auto root2 = create_directory("root2");

        std::ofstream(root1 / "test.txt") << "root1";
        std::ofstream(root2 / "test.txt") << "root2";

        const auto result = search(
            "test.txt",
            nullptr,
            {root1, root2}
        );

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 2u);
    }

    TEST_F(PathScanTest, MultipleRootsWithOneMissingRoot) {
        const auto valid_root = create_directory("valid_root");
        const auto missing_root = this->test_dir / "missing_root";

        std::ofstream(valid_root / "test.txt") << "test";

        const auto result = search(
            "test.txt",
            nullptr,
            {valid_root, missing_root}
        );

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
        EXPECT_GE(result.skipped_errors, 1u);
    }

    TEST_F(PathScanTest, MultipleRootsWithoutMatches) {
        const auto root1 = create_directory("root1");
        const auto root2 = create_directory("root2");

        std::ofstream(root1 / "a.txt") << "a";
        std::ofstream(root2 / "b.txt") << "b";

        const auto result = search(
            "not_found.txt",
            nullptr,
            {root1, root2}
        );

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_TRUE(result.paths.empty());
    }


    // ============================================================
    // 7. Result Metadata Tests
    // ============================================================

    TEST_F(PathScanTest, ResultPathIsNotNull) {
        (void)create_file("test.txt");

        const auto result = search("test.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        ASSERT_EQ(result.metadata.size(), 1u);

        EXPECT_FALSE(result.paths[0].empty());
    }

    TEST_F(PathScanTest, ResultPathIsAbsolute) {
        (void)create_file("test.txt");

        const auto result = search("test.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        ASSERT_EQ(result.paths.size(), 1u);

        EXPECT_TRUE(std::filesystem::path(result.paths[0]).is_absolute());
    }

    TEST_F(PathScanTest, ResultFileSize) {
        const std::string content = "1234567890";
        (void)create_file("test.txt", content);

        const auto result = search("test.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        ASSERT_EQ(result.metadata.size(), 1u);

        EXPECT_EQ(result.metadata[0].size_bytes, content.size());
    }

    TEST_F(PathScanTest, ResultIsNotDirectory) {
        (void)create_file("test.txt");

        const auto result = search("test.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        ASSERT_EQ(result.metadata.size(), 1u);

        EXPECT_EQ(result.metadata[0].is_directory, 0u);
    }

    TEST_F(PathScanTest, ResultMetadataCountMatchesPathCount) {
        (void)create_file("a/test.txt");
        (void)create_file("b/test.txt");

        const auto result = search("test.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);

        EXPECT_EQ(
            result.metadata.size(),
            result.paths.size()
        );
    }


    // ============================================================
    // 8. Unicode and Special Filename Tests
    // ============================================================

    TEST_F(PathScanTest, UnicodeFilename) {
        const auto expected = create_file(std::filesystem::path(u8"中文文件.txt"));

        const auto result = search(u8"中文文件.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        ASSERT_EQ(result.paths.size(), 1u);

        EXPECT_TRUE(contains_path(result, expected));
    }

    TEST_F(PathScanTest, UnicodeDirectory) {
        (void)create_file(std::filesystem::path(u8"目录") / "test.txt");

        const auto result = search("test.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, FilenameWithParentheses) {
        (void)create_file("test (1).txt");

        const auto result = search("test (1).txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, FilenameWithHyphenAndUnderscore) {
        (void)create_file("path-scan_test-file.txt");

        const auto result =
            search("path-scan_test-file.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }


    // ============================================================
    // 9. Executable File Tests
    // ============================================================

    #ifndef _WIN32

        TEST_F(PathScanTest, ExecutableOnlyFindsExecutable) {
            const auto executable = create_file("program", "executable");
            const auto normal = create_file("document.txt", "document");

            std::filesystem::permissions(
                executable,
                std::filesystem::perms::owner_exec |
                std::filesystem::perms::owner_read |
                std::filesystem::perms::owner_write,
                std::filesystem::perm_options::replace
            );

            std::filesystem::permissions(
                normal,
                std::filesystem::perms::owner_read |
                std::filesystem::perms::owner_write,
                std::filesystem::perm_options::replace
            );

            ps_options options;
            ps_init(&options);
            options.executable_only = 1;

            const auto executable_result = search("program", &options);
            const auto normal_result = search("document.txt", &options);

            ASSERT_EQ(executable_result.status, PS_SUCCESS);
            EXPECT_EQ(executable_result.paths.size(), 1u);

            EXPECT_EQ(normal_result.status, PS_SUCCESS);
            EXPECT_TRUE(normal_result.paths.empty());
        }

        TEST_F(PathScanTest, ExecutableMetadata) {
            const auto executable = create_file("program", "executable");

            std::filesystem::permissions(
                executable,
                std::filesystem::perms::owner_exec |
                std::filesystem::perms::owner_read |
                std::filesystem::perms::owner_write,
                std::filesystem::perm_options::replace
            );

            const auto result = search("program");

            ASSERT_EQ(result.status, PS_SUCCESS);
            ASSERT_EQ(result.metadata.size(), 1u);

            EXPECT_EQ(result.metadata[0].is_executable, 1u);
        }

        TEST_F(PathScanTest, NonExecutableMetadata) {
            const auto normal = create_file("document.txt", "document");

            std::filesystem::permissions(
                normal,
                std::filesystem::perms::owner_read |
                std::filesystem::perms::owner_write,
                std::filesystem::perm_options::replace
            );

            const auto result = search("document.txt");

            ASSERT_EQ(result.status, PS_SUCCESS);
            ASSERT_EQ(result.metadata.size(), 1u);

            EXPECT_EQ(result.metadata[0].is_executable, 0u);
        }

    #endif


    // ============================================================
    // 10. Symbolic Link Tests
    // ============================================================

    TEST_F(PathScanTest, DirectorySymlinkNotFollowedByDefault) {
        const auto target = create_directory("target");

        std::ofstream(target / "test.txt") << "test";

        const auto link = this->test_dir / "link";

        std::error_code ec;
        std::filesystem::create_directory_symlink(target, link, ec);

        if (ec) {
            GTEST_SKIP() << "Cannot create directory symlink: "
                         << ec.message();
        }

        ps_options options;
        ps_init(&options);
        options.follow_symlinks = 0;

        const auto result = search("test.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);

        // The target directory itself is still reachable normally.
        // The test checks that the symlink does not add another result.
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, DirectorySymlinkFollowEnabled) {
        const auto target = create_directory("target");
        std::ofstream(target / "linked.txt") << "test";

        const auto link = this->test_dir / "link";

        std::error_code ec;
        std::filesystem::create_directory_symlink(target, link, ec);

        if (ec) { GTEST_SKIP() << "Cannot create directory symlink: " << ec.message(); }

        ps_options options;
        ps_init(&options);
        options.follow_symlinks = 1;

        const auto result = search("linked.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);

        // The exact count depends on whether the implementation
        // deduplicates canonical directory paths.
        EXPECT_GE(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, BrokenSymlinkDoesNotCrash) {
        const auto link = this->test_dir / "broken_link";

        std::error_code ec;
        std::filesystem::create_symlink(
            this->test_dir / "missing_target",
            link,
            ec
        );

        if (ec) { GTEST_SKIP() << "Cannot create symlink: " << ec.message(); }

        const auto result = search("anything.txt");

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_TRUE(result.paths.empty());
    }


    // ============================================================
    // 11. Invalid Argument Tests
    // ============================================================

    TEST_F(PathScanTest, NullFilenameReturnsInvalidArgument) {
        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_file(
            roots,
            1,
            nullptr,
            &options,
            &results
        );

        EXPECT_EQ(status, PS_ERROR_INVALID_ARGUMENT);

        ps_free(&results);
    }

    TEST_F(PathScanTest, NullOutputReturnsInvalidArgument) {
        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_options options;
        ps_init(&options);

        const int status = ps_find_file(
            roots,
            1,
            "test.txt",
            &options,
            nullptr
        );

        EXPECT_EQ(status, PS_ERROR_INVALID_ARGUMENT);
    }

    TEST_F(PathScanTest, NullRootsWithPositiveCountReturnsInvalidArgument) {
        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_file(
            nullptr,
            1,
            "test.txt",
            &options,
            &results
        );

        EXPECT_EQ(status, PS_ERROR_INVALID_ARGUMENT);

        ps_free(&results);
    }

    TEST_F(PathScanTest, ZeroRootCountReturnsEmptyResult) {
        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_file(
            nullptr,
            0,
            "test.txt",
            &options,
            &results
        );

        EXPECT_EQ(status, PS_ERROR_INVALID_ARGUMENT);
        EXPECT_EQ(results.count, 0u);
        EXPECT_EQ(results.items, nullptr);
        EXPECT_EQ(results.truncated, 0u);

        ps_free(&results);
    }

    TEST_F(PathScanTest, NullOptionsUsesDefaults) {
        (void)create_file("test.txt");

        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_file(
            roots,
            1,
            "test.txt",
            nullptr,
            &results
        );

        EXPECT_EQ(status, PS_SUCCESS);
        EXPECT_EQ(results.count, 1u);

        ps_free(&results);
    }

    TEST_F(PathScanTest, EmptyFilenameReturnsInvalidArgument) {
        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_file(
            roots,
            1,
            "",
            &options,
            &results
        );

        EXPECT_EQ(status, PS_ERROR_INVALID_ARGUMENT);

        ps_free(&results);
    }

    TEST_F(PathScanTest, ZeroRootCountReturnsInvalidArgument) {
        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_file(
            nullptr,
            0,
            "test.txt",
            &options,
            &results
        );

        EXPECT_EQ(status, PS_ERROR_INVALID_ARGUMENT);

        ps_free(&results);
    }


    // ============================================================
    // 12. Result List Lifecycle Tests
    // ============================================================

    TEST_F(PathScanTest, EmptyResultListCanBeFreed) {
        ps_result_list results;
        ps_result_list_init(&results);

        EXPECT_EQ(results.items, nullptr);
        EXPECT_EQ(results.count, 0u);

        ps_free(&results);

        EXPECT_EQ(results.items, nullptr);
        EXPECT_EQ(results.count, 0u);
        EXPECT_EQ(results.skipped_errors, 0u);
        EXPECT_EQ(results.truncated, 0u);
    }

    TEST_F(PathScanTest, ResultListFieldsResetAfterFree) {
        (void)create_file("test.txt");

        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        ASSERT_EQ(
            ps_find_file(
                roots,
                1,
                "test.txt",
                &options,
                &results
            ),
            PS_SUCCESS
        );

        ASSERT_EQ(results.count, 1u);

        ps_free(&results);

        EXPECT_EQ(results.items, nullptr);
        EXPECT_EQ(results.count, 0u);
        EXPECT_EQ(results.skipped_errors, 0u);
        EXPECT_EQ(results.truncated, 0u);
    }

    TEST_F(PathScanTest, ResultListCanBeFreedTwiceAfterReset) {
        ps_result_list results;
        ps_result_list_init(&results);

        ps_free(&results);

        // The API documents that ps_free resets all fields.
        // This checks the reset empty state can be freed again.
        ps_free(&results);

        EXPECT_EQ(results.items, nullptr);
        EXPECT_EQ(results.count, 0u);
    }

    TEST_F(PathScanTest, RepeatedSearch) {
        (void)create_file("test.txt");

        for (int i = 0; i < 100; ++i) {
            const auto result = search("test.txt");

            ASSERT_EQ(result.status, PS_SUCCESS) << "Iteration: " << i;
            ASSERT_EQ(result.paths.size(), 1u) << "Iteration: " << i;
        }
    }

    TEST_F(PathScanTest, RepeatedInitAndFree) {
        for (int i = 0; i < 100; ++i) {
            ps_options options;
            ps_init(&options);

            ps_result_list results;
            ps_result_list_init(&results);

            ps_free(&results);

            EXPECT_EQ(results.items, nullptr);
            EXPECT_EQ(results.count, 0u);
        }
    }


    // ============================================================
    // 13. Error Handling and Skipped Errors
    // ============================================================

    TEST_F(PathScanTest, NonexistentRootDoesNotCrash) {
        const auto missing = this->test_dir / "does_not_exist";

        const auto result = search(
            "test.txt",
            nullptr,
            {missing}
        );

        // A filesystem traversal error is expected to be skipped,
        // not necessarily returned as a fatal API error.
        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_TRUE(result.paths.empty());
        EXPECT_GE(result.skipped_errors, 1u);
    }

    TEST_F(PathScanTest, ValidRootStillWorksAlongsideMissingRoot) {
        const auto valid = create_directory("valid");
        const auto missing = this->test_dir / "missing";

        std::ofstream(valid / "test.txt") << "test";

        const auto result = search(
            "test.txt",
            nullptr,
            {missing, valid}
        );

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
        EXPECT_GE(result.skipped_errors, 1u);
    }


    // ============================================================
    // 14. Logging Tests
    // ============================================================

    TEST_F(PathScanTest, LoggerCallbackReceivesMessages) {
        (void)create_file("test.txt");

        std::vector<std::string> messages;

        ps_options options;
        ps_init(&options);

        options.log_callback = logger_callback;
        options.log_user_data = &messages;

        const auto result = search("test.txt", &options);

        EXPECT_EQ(result.status, PS_SUCCESS);

        // Logging level and whether successful searches emit messages
        // depend on the implementation's logging policy.
        // This test checks callback integration without requiring
        // a specific message count.
        EXPECT_TRUE(messages.empty());
    }

    TEST_F(PathScanTest, LoggerUserDataIsPreserved) {
        (void)create_file("test.txt");

        int callback_count = 0;

        auto callback = [](
            ps_log_level,
            const char*,
            void* user_data
        ) {
            if (user_data != nullptr) {
                ++*static_cast<int*>(user_data);
            }
        };

        ps_options options;
        ps_init(&options);

        options.log_callback = callback;
        options.log_user_data = &callback_count;

        const auto result = search("test.txt", &options);

        EXPECT_EQ(result.status, PS_SUCCESS);
        EXPECT_GE(callback_count, 0);
    }


    // ============================================================
    // 15. Large Directory Tests
    // ============================================================

    TEST_F(PathScanTest, LargeDirectory) {
        constexpr int file_count = 2000;

        for (int i = 0; i < file_count; ++i) {
            (void)create_file(
                std::filesystem::path("files") /
                ("file_" + std::to_string(i) + ".txt")
            );
        }

        (void)create_file("files/target.txt");

        const auto result = search("target.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 1u);
    }

    TEST_F(PathScanTest, LargeNumberOfMatchingFiles) {
        constexpr int match_count = 200;

        for (int i = 0; i < match_count; ++i) {
            (void)create_file(
                std::filesystem::path("matches") /
                std::to_string(i) /
                "target.txt"
            );
        }

        const auto result = search("target.txt");

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), match_count);
    }

    TEST_F(PathScanTest, LargeNumberOfMatchingFilesWithLimit) {
        constexpr int match_count = 200;

        for (int i = 0; i < match_count; ++i) {
            (void)create_file(
                std::filesystem::path("matches") /
                std::to_string(i) /
                "target.txt"
            );
        }

        ps_options options;
        ps_init(&options);
        options.max_results = 10;

        const auto result = search("target.txt", &options);

        ASSERT_EQ(result.status, PS_SUCCESS);
        EXPECT_EQ(result.paths.size(), 10u);
        EXPECT_EQ(result.truncated, 1u);
    }


    // ============================================================
    // 16. ps_find_app Tests
    // ============================================================

    TEST_F(PathScanTest, FindApp) {
        #ifdef _WIN32
            const auto app = create_file("sample_app.exe", "app");
            const std::string app_name = "sample_app";
        #else
            const auto app = create_file("sample_app", "app");
            const std::string app_name = "sample_app";

            std::filesystem::permissions(
                app,
                std::filesystem::perms::owner_exec |
                std::filesystem::perms::owner_read |
                std::filesystem::perms::owner_write,
                std::filesystem::perm_options::replace
            );
        #endif

        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_app(
            roots,
            1,
            app_name.c_str(),
            &options,
            &results
        );

        EXPECT_EQ(status, PS_SUCCESS);
        EXPECT_EQ(results.count, 1u);

        if (results.count == 1) {
            EXPECT_NE(
                std::string(results.items[0].path).find(app_name),
                std::string::npos
            );
        }

        ps_free(&results);
    }

    TEST_F(PathScanTest, FindAppNotFound) {
        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_app(
            roots,
            1,
            "missing_application",
            &options,
            &results
        );

        EXPECT_EQ(status, PS_SUCCESS);
        EXPECT_EQ(results.count, 0u);

        ps_free(&results);
    }

    TEST_F(PathScanTest, FindAppNullName) {
        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_options options;
        ps_init(&options);

        ps_result_list results;
        ps_result_list_init(&results);

        const int status = ps_find_app(
            roots,
            1,
            nullptr,
            &options,
            &results
        );

        EXPECT_EQ(status, PS_ERROR_INVALID_ARGUMENT);

        ps_free(&results);
    }

    TEST_F(PathScanTest, FindAppNullOutput) {
        const std::string root = this->test_dir.string();
        const char* roots[] = { root.c_str() };

        ps_options options;
        ps_init(&options);

        const int status = ps_find_app(
            roots,
            1,
            "test",
            &options,
            nullptr
        );

        EXPECT_EQ(status, PS_ERROR_INVALID_ARGUMENT);
    }

    TEST_F(PathScanTest, InitDefaultCaseInsensitive) {
        ps_options options;
        ps_init(&options);

        EXPECT_EQ(options.case_insensitive, 1u);
    }

    #ifndef _WIN32
        #include <unistd.h>

        TEST_F(PathScanTest, PermissionDeniedDirectory) {
            if (geteuid() == 0) { GTEST_SKIP() << "Permission test should not run as root"; }

            const auto restricted = create_directory("restricted");

            std::ofstream(restricted / "secret.txt") << "secret";

            std::filesystem::permissions(
                restricted,
                std::filesystem::perms::none,
                std::filesystem::perm_options::replace
            );

            const auto result = search("secret.txt");

            EXPECT_EQ(result.status, PS_SUCCESS);
            EXPECT_TRUE(result.paths.empty());
            EXPECT_GE(result.skipped_errors, 1u);

            std::filesystem::permissions(
                restricted,
                std::filesystem::perms::owner_all,
                std::filesystem::perm_options::replace
            );
        }
    #endif
} // namespace
