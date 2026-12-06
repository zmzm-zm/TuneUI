#include <tuneui/runtime/JsonFileWatcher.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <system_error>

namespace tuneui {
namespace {

std::uint64_t hashContent(const std::string& content) {
    // 64-bit FNV-1a: inexpensive and sufficient for detecting edited JSON files.
    constexpr std::uint64_t offsetBasis = 14695981039346656037ull;
    constexpr std::uint64_t prime = 1099511628211ull;
    std::uint64_t hash = offsetBasis;
    for (const unsigned char byte : content) {
        hash ^= byte;
        hash *= prime;
    }
    return hash;
}

} // namespace

void JsonFileWatcher::reset(std::vector<std::filesystem::path> files) {
    for (auto& file : files) {
        std::error_code error;
        file = std::filesystem::absolute(file, error).lexically_normal();
        if (error) file = file.lexically_normal();
    }
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());

    files_ = std::move(files);
    baseline_ = capture(files_);
    observed_ = baseline_;
    observedSince_ = Clock::now();
    lastPoll_ = observedSince_;
    attempted_ = false;
}

bool JsonFileWatcher::poll(
    std::chrono::milliseconds pollInterval,
    std::chrono::milliseconds debounceInterval) {
    const auto now = Clock::now();
    if (pollInterval.count() > 0 && now - lastPoll_ < pollInterval) return false;
    lastPoll_ = now;

    std::vector<Snapshot> current = capture(files_);
    if (current != observed_) {
        observed_ = std::move(current);
        observedSince_ = now;
        attempted_ = false;
        return false;
    }

    if (observed_ == baseline_ || attempted_) return false;
    if (debounceInterval.count() > 0 && now - observedSince_ < debounceInterval) return false;
    return true;
}

void JsonFileWatcher::markAttempted(bool accepted) {
    attempted_ = true;
    if (accepted) baseline_ = observed_;
}

std::vector<std::filesystem::path> JsonFileWatcher::changedFiles() const {
    std::vector<std::filesystem::path> result;
    const std::size_t count = std::min(baseline_.size(), observed_.size());
    for (std::size_t i = 0; i < count; ++i) {
        if (!(baseline_[i] == observed_[i])) result.push_back(observed_[i].path);
    }
    return result;
}

std::vector<JsonFileWatcher::Snapshot> JsonFileWatcher::capture(
    const std::vector<std::filesystem::path>& files) {
    std::vector<Snapshot> result;
    result.reserve(files.size());

    for (const auto& path : files) {
        Snapshot snapshot;
        snapshot.path = path;

        std::error_code error;
        snapshot.exists = std::filesystem::exists(path, error) && !error;
        if (!snapshot.exists) {
            result.push_back(std::move(snapshot));
            continue;
        }

        error.clear();
        snapshot.directory = std::filesystem::is_directory(path, error) && !error;
        error.clear();
        snapshot.modified = std::filesystem::last_write_time(path, error);
        if (error) snapshot.modified = {};

        if (snapshot.directory) {
            std::vector<std::string> entries;
            std::filesystem::directory_iterator iterator(path, error);
            const std::filesystem::directory_iterator end;
            if (!error) {
                for (; iterator != end; iterator.increment(error)) {
                    if (error) break;
                    std::error_code typeError;
                    const bool isDirectory = iterator->is_directory(typeError) && !typeError;
                    entries.push_back((isDirectory ? "D:" : "F:") +
                                      iterator->path().filename().generic_string());
                }
            }
            if (!error) {
                std::sort(entries.begin(), entries.end());
                std::string listing;
                for (const std::string& entry : entries) {
                    listing += entry;
                    listing.push_back('\n');
                }
                snapshot.readable = true;
                snapshot.contentHash = hashContent(listing);
                snapshot.size = entries.size();
            }
        } else {
            snapshot.size = std::filesystem::file_size(path, error);
            if (error) snapshot.size = 0;

            std::ifstream input(path, std::ios::binary);
            if (input) {
                const std::istreambuf_iterator<char> begin(input);
                const std::istreambuf_iterator<char> end;
                const std::string content(begin, end);
                if (input.eof() || input.good()) {
                    snapshot.readable = true;
                    snapshot.contentHash = hashContent(content);
                }
            }
        }

        result.push_back(std::move(snapshot));
    }
    return result;
}

} // namespace tuneui
