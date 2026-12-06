#pragma once

#include <cstddef>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace tuneui {

enum class LogLevel {
    trace,
    debug,
    info,
    warn,
    error,
    critical,
    off
};

/** TuneUI 进程级日志器的配置。 */
struct LoggerConfig {
    LogLevel level = LogLevel::info;
    bool console = true;
    bool file = false;
    std::filesystem::path filePath = "logs/tuneui.log";
    std::size_t maxFileSize = 5 * 1024 * 1024;
    std::size_t maxFiles = 3;
    std::string pattern = "[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%n] %v";
};

/**
 * TuneUI 进程级日志接口。
 *
 * 第一次写日志时会自动创建默认控制台日志器。需要自定义级别或滚动文件时，
 * 应先调用 initialize()。公开接口不会暴露 spdlog 类型。
 */
class Logger final {
public:
    Logger() = delete;

    /** 按配置替换当前日志器；失败时保留旧日志器。 */
    static bool initialize(const LoggerConfig& config = {}) noexcept;
    /** 释放当前日志目标；之后再次写日志会重新创建默认日志器。 */
    static void shutdown() noexcept;

    static void setLevel(LogLevel level) noexcept;
    static LogLevel level() noexcept;
    static void flush() noexcept;
    static void write(LogLevel level, std::string_view message) noexcept;

    static void trace(std::string_view message) noexcept;
    static void debug(std::string_view message) noexcept;
    static void info(std::string_view message) noexcept;
    static void warn(std::string_view message) noexcept;
    static void error(std::string_view message) noexcept;
    static void critical(std::string_view message) noexcept;

    template <typename... Args>
    static void trace(std::format_string<Args...> format, Args&&... args) {
        write(LogLevel::trace, std::format(format, std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void debug(std::format_string<Args...> format, Args&&... args) {
        write(LogLevel::debug, std::format(format, std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void info(std::format_string<Args...> format, Args&&... args) {
        write(LogLevel::info, std::format(format, std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void warn(std::format_string<Args...> format, Args&&... args) {
        write(LogLevel::warn, std::format(format, std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void error(std::format_string<Args...> format, Args&&... args) {
        write(LogLevel::error, std::format(format, std::forward<Args>(args)...));
    }

    template <typename... Args>
    static void critical(std::format_string<Args...> format, Args&&... args) {
        write(LogLevel::critical, std::format(format, std::forward<Args>(args)...));
    }
};

} // namespace tuneui
