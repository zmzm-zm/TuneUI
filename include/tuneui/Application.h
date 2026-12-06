#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

#include <tuneui/document/Document.h>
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
    // Poll the project manifest and referenced JSON files while Application runs.
    bool enableJsonHotReload = true;
    // File polling cadence and quiet time required before attempting a reload.
    int jsonHotReloadPollIntervalMs = 200;
    int jsonHotReloadDebounceMs = 250;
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

    /** Queue a document property update for the next runtime synchronization point. */
    bool setProperty(const NodeId& nodeId, const std::string& name, Json value);
    /** Queue removal of a serialized document property. */
    bool removeProperty(const NodeId& nodeId, const std::string& name);
    /** Queue a layout update for a document node. */
    bool setLayout(const NodeId& nodeId, Json layout);
    /** Queue insertion into a page layer or an existing parent node. */
    bool insertNode(
        const std::string& pageId,
        const std::string& layerId,
        const NodeId& parentId,
        NodeData node);
    /** Queue removal of a document node and its descendants. */
    bool removeNode(const NodeId& nodeId);
    /** Queue a widget type change; the runtime widget is replaced on synchronization. */
    bool setNodeType(const NodeId& nodeId, std::string type);
    /** Queue a move to a layer root or another node's child list. */
    bool moveNode(const NodeId& nodeId, const std::string& targetPageId,
                  const std::string& targetLayerId, const NodeId& targetParentId = {},
                  std::size_t index = static_cast<std::size_t>(-1));

    /** Layer editing API. Layer and child order use zero-based indices. */
    bool insertLayer(const std::string& pageId, LayerData layer,
                     std::size_t index = static_cast<std::size_t>(-1));
    bool removeLayer(const std::string& pageId, const std::string& layerId);
    bool moveLayer(const std::string& pageId, const std::string& layerId, std::size_t index);
    bool setLayerZIndex(const std::string& pageId, const std::string& layerId, int zIndex);
    bool setLayerClip(const std::string& pageId, const std::string& layerId, bool clip);
    bool setLayerLayout(const std::string& pageId, const std::string& layerId, Json layout);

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
