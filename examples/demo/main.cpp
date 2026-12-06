#include <tuneui/Application.h>
#include <tuneui/log/Logger.h>

#include <cstdlib>
#include <cstdio>
#include <print>
#include <string>

int main(int argc, char** argv) {
    tuneui::ApplicationConfig config;
    config.projectPath = std::filesystem::path(TUNEUI_SOURCE_DIR) / "ui/project.json";

    // 命令行只保留帧数限制，供自动化冒烟测试使用。
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--frames" && i + 1 < argc) {
            try {
                config.maxFrames = std::stoi(argv[++i]);
            } catch (...) {
                std::println(stderr, "Invalid value for --frames");
                return EXIT_FAILURE;
            }
            if (config.maxFrames < 1) {
                std::println(stderr, "--frames must be a positive integer");
                return EXIT_FAILURE;
            }
        } else {
            std::println(stderr, "Unknown or incomplete argument: {}", arg);
            return EXIT_FAILURE;
        }
    }

    tuneui::Application app(config);
    app.setOnClick("start_button", [] {
        tuneui::Logger::info("Start button clicked");
    });
    app.setOnClick("settings_button", [] {
        tuneui::Logger::info("Settings button clicked");
    });
    return app.run();
}
