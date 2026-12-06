#include <tuneui/log/Logger.h>

#include <algorithm>
#include <memory>
#include <mutex>
#include <vector>

#include <spdlog/logger.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>

namespace tuneui {
namespace {
    std::mutex& loggerMutex() {
        static std::mutex mutex;
        return mutex;
    }

    std::shared_ptr<spdlog::logger>& loggerStorage() {
        static std::shared_ptr<spdlog::logger> logger;
        return logger;
    }

    spdlog::level::level_enum toSpdlogLevel(LogLevel level) noexcept {
        switch (level) {
            case LogLevel::trace: return spdlog::level::trace;
            case LogLevel::debug: return spdlog::level::debug;
            case LogLevel::info: return spdlog::level::info;
            case LogLevel::warn: return spdlog::level::warn;
            case LogLevel::error: return spdlog::level::err;
            case LogLevel::critical: return spdlog::level::critical;
            case LogLevel::off: return spdlog::level::off;
        }
        return spdlog::level::info;
    }

    LogLevel fromSpdlogLevel(spdlog::level::level_enum level) noexcept {
        switch (level) {
            case spdlog::level::trace: return LogLevel::trace;
            case spdlog::level::debug: return LogLevel::debug;
            case spdlog::level::info: return LogLevel::info;
            case spdlog::level::warn: return LogLevel::warn;
            case spdlog::level::err: return LogLevel::error;
            case spdlog::level::critical: return LogLevel::critical;
            case spdlog::level::off: return LogLevel::off;
            default: return LogLevel::info;
        }
    }

    std::shared_ptr<spdlog::logger> currentLogger() {
        std::lock_guard lock(loggerMutex());
        auto& logger = loggerStorage();
        if (!logger) {
            auto sink = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
            logger = std::make_shared<spdlog::logger>("TuneUI", std::move(sink));
            logger->set_level(spdlog::level::info);
            logger->flush_on(spdlog::level::err);
            logger->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%n] %v");
        }
        return logger;
    }
} // namespace

bool Logger::initialize(const LoggerConfig& config) noexcept {
    try {
        std::vector<spdlog::sink_ptr> sinks;

        if (config.console) {
            sinks.push_back(std::make_shared<spdlog::sinks::stderr_color_sink_mt>());
        }

        if (config.file) {
            if (config.filePath.empty()) {
                return false;
            }

            const auto parent = config.filePath.parent_path();
            if (!parent.empty()) {
                std::filesystem::create_directories(parent);
            }

            const auto maxFileSize = std::max<std::size_t>(config.maxFileSize, 1);
            const auto maxFiles = std::max<std::size_t>(config.maxFiles, 1);
            sinks.push_back(
                std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                    config.filePath.string(),
                    maxFileSize,
                    maxFiles));
        }

        if (sinks.empty()) {
            sinks.push_back(std::make_shared<spdlog::sinks::null_sink_mt>());
        }

        auto logger = std::make_shared<spdlog::logger>("TuneUI", sinks.begin(), sinks.end());
        logger->set_level(toSpdlogLevel(config.level));
        logger->flush_on(spdlog::level::err);
        if (!config.pattern.empty()) {
            logger->set_pattern(config.pattern);
        }

        {
            std::lock_guard lock(loggerMutex());
            loggerStorage() = std::move(logger);
        }
        return true;
    } catch (...) {
        return false;
    }
}

void Logger::shutdown() noexcept {
    try {
        std::lock_guard lock(loggerMutex());
        loggerStorage().reset();
    } catch (...) {}
}

void Logger::setLevel(LogLevel level) noexcept {
    try {
        currentLogger()->set_level(toSpdlogLevel(level));
    } catch (...) {}
}

LogLevel Logger::level() noexcept {
    try {
        return fromSpdlogLevel(currentLogger()->level());
    } catch (...) {
        return LogLevel::info;
    }
}

void Logger::flush() noexcept {
    try {
        currentLogger()->flush();
    } catch (...) {}
}

void Logger::write(LogLevel level, std::string_view message) noexcept {
    try {
        currentLogger()->log(toSpdlogLevel(level), "{}", std::string(message));
    } catch (...) {}
}

void Logger::trace(std::string_view message) noexcept {
    write(LogLevel::trace, message);
}

void Logger::debug(std::string_view message) noexcept {
    write(LogLevel::debug, message);
}

void Logger::info(std::string_view message) noexcept {
    write(LogLevel::info, message);
}

void Logger::warn(std::string_view message) noexcept {
    write(LogLevel::warn, message);
}

void Logger::error(std::string_view message) noexcept {
    write(LogLevel::error, message);
}

void Logger::critical(std::string_view message) noexcept {
    write(LogLevel::critical, message);
}
} // namespace tuneui
