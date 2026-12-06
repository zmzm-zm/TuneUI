#include <tuneui/Application.h>

#include <cstdlib>
#include <print>
#include <string>

int main(int argc, char** argv) {
    tuneui::ApplicationConfig config;
    config.projectPath = std::filesystem::path(TUNEUI_SOURCE_DIR) / "ui/project.json";

    // Only keep the frame limit as a command-line option for automated smoke tests.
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
            std::println(stderr, "Unknown or incomplete argument: ", arg);
            return EXIT_FAILURE;
        }
    }

    tuneui::Application app(config);
    app.setOnClick("start_button", [] {
        std::println("Start button clicked");
    });
    app.setOnClick("settings_button", [] {
        std::println("Settings button clicked");
    });
    return app.run();
}
