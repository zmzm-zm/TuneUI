#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace tuneui {

/**
 * Polls JSON files and project directories and reports stable content changes.
 *
 * The watcher compares content hashes as well as file metadata, so same-size
 * edits are detected even on filesystems with coarse timestamp resolution.
 * It does not own a thread and must be polled from the application thread.
 */
class JsonFileWatcher {
public:
    using Clock = std::chrono::steady_clock;

    /** Establishes a clean baseline for the supplied files. */
    void reset(std::vector<std::filesystem::path> files);

    /**
     * Returns true once when the watched files differ from the baseline and
     * remain unchanged for the debounce interval.
     */
    bool poll(std::chrono::milliseconds pollInterval,
              std::chrono::milliseconds debounceInterval);

    /**
     * Records the stable snapshot as attempted. On success it also becomes
     * the new baseline; on failure the watcher waits for another edit.
     */
    void markAttempted(bool accepted);

    /** Returns paths whose current stable snapshot differs from the baseline. */
    std::vector<std::filesystem::path> changedFiles() const;

private:
    struct Snapshot {
        std::filesystem::path path;
        bool exists = false;
        bool readable = false;
        bool directory = false;
        std::uintmax_t size = 0;
        std::filesystem::file_time_type modified{};
        std::uint64_t contentHash = 0;

        bool operator==(const Snapshot&) const = default;
    };

    std::vector<std::filesystem::path> files_;
    std::vector<Snapshot> baseline_;
    std::vector<Snapshot> observed_;
    Clock::time_point observedSince_ = Clock::now();
    Clock::time_point lastPoll_ = Clock::now();
    bool attempted_ = false;

    static std::vector<Snapshot> capture(const std::vector<std::filesystem::path>& files);
};

} // namespace tuneui
