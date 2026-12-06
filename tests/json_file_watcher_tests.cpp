#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

#include <tuneui/runtime/JsonFileWatcher.h>

namespace tuneui {
namespace {

class TemporaryJsonDirectory {
public:
    TemporaryJsonDirectory() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::current_path() /
               ("tuneui_json_watcher_" + std::to_string(stamp));
        std::error_code error;
        std::filesystem::create_directories(path, error);
        if (error) {
            throw std::filesystem::filesystem_error(
                "Unable to create JSON watcher test directory", path, error);
        }
    }

    ~TemporaryJsonDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }

    void write(const std::filesystem::path& relative, const std::string& contents) const {
        const auto destination = path / relative;
        std::error_code error;
        std::filesystem::create_directories(destination.parent_path(), error);
        if (error) {
            throw std::filesystem::filesystem_error(
                "Unable to create JSON watcher test parent directory",
                destination.parent_path(), error);
        }
        std::ofstream output(destination, std::ios::binary | std::ios::trunc);
        if (!output) {
            throw std::runtime_error("Unable to write JSON watcher test file: " + destination.string());
        }
        output << contents;
        output.close();
        if (!output) {
            throw std::runtime_error("Unable to finish writing JSON watcher test file: " + destination.string());
        }
    }

    std::filesystem::path path;
};

TEST(JsonFileWatcher, ReportsAStableChangedFileOnce) {
    TemporaryJsonDirectory directory;
    directory.write("page.json", R"({"text":"before"})");

    JsonFileWatcher watcher;
    watcher.reset({directory.path / "page.json"});

    directory.write("page.json", R"({"text":"after"})");
    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    EXPECT_TRUE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    EXPECT_EQ(watcher.changedFiles().size(), 1u);

    watcher.markAttempted(true);
    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    EXPECT_TRUE(watcher.changedFiles().empty());
}

TEST(JsonFileWatcher, DetectsSameSizeContentChanges) {
    TemporaryJsonDirectory directory;
    directory.write("page.json", "abc");

    JsonFileWatcher watcher;
    watcher.reset({directory.path / "page.json"});
    directory.write("page.json", "xyz"); // Same size; hash must detect the edit.

    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    EXPECT_TRUE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
}

TEST(JsonFileWatcher, RejectedSnapshotIsNotRetriedUntilAnotherEdit) {
    TemporaryJsonDirectory directory;
    directory.write("project.json", R"({"version":1})");

    JsonFileWatcher watcher;
    watcher.reset({directory.path / "project.json"});
    directory.write("project.json", R"({ invalid json })");

    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    ASSERT_TRUE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    watcher.markAttempted(false);
    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));

    directory.write("project.json", R"({"version":2})");
    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    EXPECT_TRUE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
}

TEST(JsonFileWatcher, DetectsFileCreationAfterInitialBaseline) {
    TemporaryJsonDirectory directory;
    const auto newPage = directory.path / "pages" / "new.json";

    JsonFileWatcher watcher;
    watcher.reset({newPage});
    directory.write("pages/new.json", R"({"id":"new"})");

    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    EXPECT_TRUE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
}


TEST(JsonFileWatcher, DetectsNewEntriesInWatchedDirectories) {
    TemporaryJsonDirectory directory;
    std::error_code error;
    const auto pages = directory.path / "pages";
    std::filesystem::create_directories(pages, error);
    ASSERT_FALSE(error);

    JsonFileWatcher watcher;
    watcher.reset({pages});
    directory.write("pages/new_page.json", R"({"id":"new_page"})");

    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    EXPECT_TRUE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
}

TEST(JsonFileWatcher, DetectsFileRemoval) {
    TemporaryJsonDirectory directory;
    directory.write("page.json", R"({"id":"main"})");

    JsonFileWatcher watcher;
    const auto page = directory.path / "page.json";
    watcher.reset({page});

    std::error_code error;
    ASSERT_TRUE(std::filesystem::remove(page, error));
    ASSERT_FALSE(error);
    EXPECT_FALSE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
    EXPECT_TRUE(watcher.poll(std::chrono::milliseconds(0), std::chrono::milliseconds(0)));
}

} // namespace
} // namespace tuneui
