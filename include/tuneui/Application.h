#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include <tuneui/render/Math.h>
#include <tuneui/widgets/WidgetRegistry.h>

namespace tuneui {

/** Configuration shared by automatic and manual Application modes. */
struct ApplicationConfig {
    // Resolved from the process working directory. Keep project assets relative
    // to this manifest; UIDocument validates paths inside the project directory.
    std::filesystem::path projectPath = "./ui/project.json";
    std::string windowTitle; // Empty means use the project name.
    bool vsync = true;
    float fontPixelHeight = 24.0f;
    int maxFrames = -1; // -1 runs until the window closes; useful for smoke tests.
};

/**
 * Owns the normal TuneUI application lifecycle.
 *
 * Automatic mode:
 *   Application app;
 *   app.setOnClick("start", [] {});
 *   return app.run();
 *
 * Manual mode:
 *   Application app;
 *   if (!app.initialize()) return 1;
 *   while (!app.shouldClose()) {
 *       app.pollEvents();
 *       app.update();
 *       app.render(); // includes begin/end frame and buffer swap
 *   }
 *
 * All OpenGL resources are created and destroyed while the owned context is
 * valid. Low-level Window/Renderer APIs remain available for advanced users.
 */
class Application {
public:
    using ClickHandler = std::function<void()>;

    Application();
    explicit Application(ApplicationConfig config);
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) noexcept;
    Application& operator=(Application&&) noexcept;

    void setConfig(ApplicationConfig config);
    const ApplicationConfig& config() const;

    /** Register a runtime click handler by JSON widget ID. */
    void setOnClick(std::string widgetId, ClickHandler handler);
    /** Register an application-specific widget type before initialize(). */
    bool registerWidget(WidgetDescriptor descriptor);

    /** Initializes document, runtime widgets, window, renderer and project font. */
    bool initialize();
    /** Automatic mode: initialize, run the frame loop, then release resources. */
    int run();
    /** Manual mode: process pending OS events. */
    void pollEvents();
    /** Manual mode: dispatch input to widgets and finish the input frame. */
    void update();
    /** Draws and presents one frame; no beginFrame/endFrame/swap calls needed. */
    bool render();
    bool shouldClose() const;
    void requestClose();
    void shutdown();

    bool isInitialized() const;
    const std::string& lastError() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace tuneui
