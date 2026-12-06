#include <tuneui/Application.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include <tuneui/document/Document.h>
#include <tuneui/log/Logger.h>
#include <tuneui/platform/Window.h>
#include <tuneui/render/Font.h>
#include <tuneui/render/Renderer.h>
#include <tuneui/runtime/RuntimeReconciler.h>
#include <tuneui/runtime/JsonFileWatcher.h>
#include <tuneui/ui/InputDispatcher.h>
#include <tuneui/ui/Widget.h>
#include <tuneui/widgets/WidgetFactory.h>

namespace tuneui {
namespace {
Color pageBackground(const PageData& page) {
    const auto& value = page.background;
    if (value.is_array() && value.size() == 4 &&
        value[0].is_number() && value[1].is_number() &&
        value[2].is_number() && value[3].is_number()) {
        return {value[0].get<float>(), value[1].get<float>(),
                value[2].get<float>(), value[3].get<float>()};
    }
    return {0.055f, 0.065f, 0.085f, 1.0f};
}

std::vector<std::filesystem::path> jsonWatchPaths(const UIDocument& document) {
    std::vector<std::filesystem::path> paths;
    const DocumentData& data = document.data();
    if (!data.projectFile.empty()) paths.push_back(data.projectFile);
    if (!data.rootDirectory.empty()) {
        paths.push_back(data.rootDirectory);
        std::error_code error;
        std::filesystem::recursive_directory_iterator iterator(
            data.rootDirectory,
            std::filesystem::directory_options::skip_permission_denied,
            error);
        const std::filesystem::recursive_directory_iterator end;
        for (; !error && iterator != end; iterator.increment(error)) {
            const std::filesystem::path entryPath = iterator->path();
            std::error_code typeError;
            if (iterator->is_directory(typeError) && !typeError) {
                const std::string name = entryPath.filename().string();
                if (name == ".git" || name == "build" || name == "cmake-build-debug" ||
                    name == "third_party" || name == ".cache") {
                    iterator.disable_recursion_pending();
                    continue;
                }
                paths.push_back(entryPath);
            } else if (!typeError && entryPath.extension() == ".json") {
                // Also watch unreferenced JSON files: a manifest may be edited
                // to reference a page that currently contains invalid JSON.
                paths.push_back(entryPath);
            }
        }
    }
    for (const PageData& page : data.pages) {
        if (!page.source.empty()) paths.push_back(page.source);
    }
    for (const ComponentData& component : data.components) {
        if (!component.source.empty()) paths.push_back(component.source);
    }
    return paths;
}

std::optional<std::filesystem::path> defaultFontPath(const DocumentData& data) {
    if (data.defaultFont.empty()) return std::nullopt;
    for (const ResourceData& resource : data.resources) {
        if (resource.id == data.defaultFont && resource.type == "font") {
            return (data.rootDirectory / resource.path).lexically_normal();
        }
    }
    return std::nullopt;
}

std::string documentErrors(const UIDocument& document) {
    std::string message;
    for (const DocumentError& item : document.errors()) {
        if (!message.empty()) message += "\n  ";
        message += item.message;
        if (!item.file.empty()) message += " [" + item.file.string() + "]";
        if (!item.pointer.empty()) message += " " + item.pointer;
    }
    return message;
}
}

struct Application::Impl {
    ApplicationConfig config;
    UIDocument document;
    WidgetRegistry registry;
    std::unique_ptr<WidgetFactory> factory;
    RuntimeTree runtime;
    RuntimeReconciler reconciler;
    JsonFileWatcher jsonWatcher;
    std::string activePageId;
    const PageData* page = nullptr;
    Window window;
    Renderer renderer;
    FontManager fonts;
    InputDispatcher input;
    std::unordered_map<std::string, ClickHandler> clickHandlers;
    std::string error;
    bool initialized = false;
    bool closeRequested = false;
    std::vector<WidgetDescriptor> customWidgets;
    std::uint64_t failedReconcileRevision = 0;

    bool synchronize() {
        if (!initialized || !factory || !runtime.root) return false;
        if (document.pendingChangeSet().empty()) return true;

        for (const ChangeSet::Change& change : document.pendingChangeSet().changes) {
            if (change.kind == ChangeSet::Kind::NodeRemoved ||
                change.kind == ChangeSet::Kind::NodeMoved ||
                change.kind == ChangeSet::Kind::NodeTypeChanged ||
                change.kind == ChangeSet::Kind::LayerRemoved ||
                change.kind == ChangeSet::Kind::LayerMoved) {
                // Clear pointer capture before a structural edit can destroy its target.
                input.reset(*runtime.root);
                break;
            }
        }

        std::vector<std::string> reconcileErrors;
        if (!reconciler.reconcile(document, activePageId, *factory, runtime, reconcileErrors)) {
            error = "Failed to synchronize UI document changes:";
            for (const std::string& item : reconcileErrors) error += "\n  " + item;

            const std::uint64_t revision = document.pendingChangeSet().revision;
            if (failedReconcileRevision != revision) {
                Logger::error("{}", error);
                failedReconcileRevision = revision;
            }
            return false;
        }

        failedReconcileRevision = 0;
        error.clear();
        for (const auto& [id, handler] : clickHandlers) {
            const auto widget = runtime.nodes.find(id);
            if (widget != runtime.nodes.end() && widget->second) {
                widget->second->setOnClick(handler);
            }
        }
        return true;
    }

    void pollJsonHotReload() {
        if (!initialized || !config.enableJsonHotReload) return;

        const auto pollInterval = std::chrono::milliseconds(
            std::max(0, config.jsonHotReloadPollIntervalMs));
        const auto debounceInterval = std::chrono::milliseconds(
            std::max(0, config.jsonHotReloadDebounceMs));
        if (!jsonWatcher.poll(pollInterval, debounceInterval)) return;

        UIDocument candidateDocument;
        if (!candidateDocument.load(config.projectPath)) {
            error = "JSON hot reload rejected; the previous UI is still active: " +
                    documentErrors(candidateDocument);
            Logger::error("{}", error);
            // Refresh directory watches too: a manifest may refer to a page
            // that does not exist yet and is created after this failed attempt.
            jsonWatcher.reset(jsonWatchPaths(document));
            return;
        }

        const DocumentData& candidateData = candidateDocument.data();
        std::string nextPageId = activePageId;
        if (candidateDocument.findPage(nextPageId) == nullptr) {
            nextPageId = candidateData.startupPage.empty()
                ? candidateData.pages.front().id
                : candidateData.startupPage;
        }

        RuntimeTree candidateRuntime = factory->create(candidateDocument, nextPageId);
        if (!candidateRuntime.valid()) {
            error = "JSON hot reload rejected while creating runtime widgets; the previous UI is still active:";
            for (const std::string& item : candidateRuntime.errors()) {
                error += "\n  " + item;
            }
            Logger::error("{}", error);
            // Refresh directory watches too: a manifest may refer to a page
            // that does not exist yet and is created after this failed attempt.
            jsonWatcher.reset(jsonWatchPaths(document));
            return;
        }

        for (const auto& [id, handler] : clickHandlers) {
            const auto widget = candidateRuntime.nodes.find(id);
            if (widget != candidateRuntime.nodes.end() && widget->second) {
                widget->second->setOnClick(handler);
            }
        }

        const auto oldFontPath = defaultFontPath(document.data());
        const auto newFontPath = defaultFontPath(candidateData);
        const bool fontChanged = oldFontPath != newFontPath;
        FontManager candidateFonts;
        bool candidateFontLoaded = false;
        if (fontChanged && newFontPath) {
            candidateFontLoaded = candidateFonts.load(
                "default", newFontPath->string(), config.fontPixelHeight);
            if (!candidateFontLoaded) {
                Logger::warn("Unable to load updated default font '{}'; text will use the no-font fallback",
                             newFontPath->string());
            }
        }

        const int newWidth = candidateData.designSize.at(0).get<int>();
        const int newHeight = candidateData.designSize.at(1).get<int>();
        const std::string newTitle = config.windowTitle.empty()
            ? candidateData.name
            : config.windowTitle;
        const bool designSizeChanged =
            document.data().designSize != candidateData.designSize;

        // Replacing the retained tree invalidates all previous input pointers.
        if (runtime.root) input.reset(*runtime.root);
        document = std::move(candidateDocument);
        runtime = std::move(candidateRuntime);
        activePageId = std::move(nextPageId);
        page = document.findPage(activePageId);

        if (fontChanged) {
            fonts.clear();
            if (candidateFontLoaded) fonts = std::move(candidateFonts);
        }
        if (designSizeChanged) window.setSize(newWidth, newHeight);
        if (config.windowTitle.empty()) window.setTitle(newTitle);

        failedReconcileRevision = 0;
        error.clear();
        jsonWatcher.reset(jsonWatchPaths(document));
        Logger::info("JSON hot reload applied for project '{}'", document.data().name);
    }

    bool initialize() {
        if (initialized) return true;
        error.clear();
        closeRequested = false;
        if (!document.load(config.projectPath)) {
            error = "Failed to load UI project: " + config.projectPath.string();
            for (const auto& item : document.errors()) {
                error += "\n  " + item.message;
                if (!item.file.empty()) error += " [" + item.file.string() + "]";
                if (!item.pointer.empty()) error += " " + item.pointer;
            }
            Logger::error("{}", error);
            return false;
        }
        const auto& data = document.data();
        if (data.pages.empty()) {
            error = "UI project contains no pages";
            Logger::error("{}", error);
            return false;
        }
        activePageId = data.startupPage.empty() ? data.pages.front().id : data.startupPage;
        page = document.findPage(activePageId);
        if (!page) {
            error = "Startup page not found: " + activePageId;
            Logger::error("{}", error);
            return false;
        }

        registry = WidgetRegistry{};
        registerBuiltinWidgets(registry);
        for (const auto& descriptor : customWidgets) {
            if (!registry.registerWidget(descriptor)) {
                error = "Failed to register custom widget type: " + descriptor.type;
                Logger::error("{}", error);
                return false;
            }
        }
        factory = std::make_unique<WidgetFactory>(registry);
        runtime = factory->create(document, activePageId);
        if (!runtime.valid()) {
            error = "Failed to create runtime widget tree:";
            for (const auto& item : runtime.errors()) error += "\n  " + item;
            runtime = {};
            Logger::error("{}", error);
            return false;
        }
        for (const auto& [id, handler] : clickHandlers) {
            if (auto it = runtime.nodes.find(id); it != runtime.nodes.end() && it->second)
                it->second->setOnClick(handler);
        }

        const int width = data.designSize.at(0).get<int>();
        const int height = data.designSize.at(1).get<int>();
        const std::string title = config.windowTitle.empty() ? data.name : config.windowTitle;
        if (!window.init(width, height, title)) {
            error = "Failed to initialize GLFW window/OpenGL context";
            Logger::error("{}", error);
            return false;
        }
        window.setVSync(config.vsync);
        if (!renderer.init()) {
            error = "Failed to initialize renderer";
            Logger::error("{}", error);
            shutdown();
            return false;
        }

        // Font paths are declared as project resources and resolved relative to
        // the manifest by UIDocument. No platform-specific system font path.
        if (!data.defaultFont.empty()) {
            for (const auto& resource : data.resources) {
                if (resource.id == data.defaultFont && resource.type == "font") {
                    if (!fonts.load("default", (data.rootDirectory / resource.path).string(), config.fontPixelHeight))
                        Logger::warn("Failed to load default font resource '{}'", resource.id);
                    break;
                }
            }
        }
        initialized = true;
        if (config.enableJsonHotReload) {
            jsonWatcher.reset(jsonWatchPaths(document));
            Logger::info("JSON hot reload enabled (poll={}ms, debounce={}ms)",
                         std::max(0, config.jsonHotReloadPollIntervalMs),
                         std::max(0, config.jsonHotReloadDebounceMs));
        }
        Logger::info("Application initialized for project '{}'", data.name);
        return true;
    }

    void shutdown() {
        if (window.isValid()) window.makeCurrent();
        fonts.clear();
        renderer.shutdown();
        if (runtime.root) input.reset(*runtime.root);
        runtime = {};
        factory.reset();
        page = nullptr;
        activePageId.clear();
        failedReconcileRevision = 0;
        jsonWatcher.reset({});
        initialized = false;
    }
};

Application::Application() : impl_(std::make_unique<Impl>()) {}
Application::Application(ApplicationConfig config) : Application() { impl_->config = std::move(config); }
Application::~Application() { shutdown(); }
Application::Application(Application&&) noexcept = default;
Application& Application::operator=(Application&&) noexcept = default;

void Application::setConfig(ApplicationConfig config) {
    if (!impl_) impl_ = std::make_unique<Impl>();
    if (impl_->initialized) shutdown();
    impl_->config = std::move(config);
}
const ApplicationConfig& Application::config() const { return impl_->config; }
void Application::setOnClick(std::string id, ClickHandler handler) {
    if (!impl_) impl_ = std::make_unique<Impl>();
    auto [it, inserted] = impl_->clickHandlers.insert_or_assign(std::move(id), std::move(handler));
    (void)inserted;
    if (impl_->initialized) {
        if (auto widget = impl_->runtime.nodes.find(it->first); widget != impl_->runtime.nodes.end() && widget->second)
            widget->second->setOnClick(it->second);
    }
}
bool Application::registerWidget(WidgetDescriptor descriptor) {
    if (!impl_ || impl_->initialized || descriptor.type.empty() || !descriptor.creator) return false;
    impl_->customWidgets.push_back(std::move(descriptor));
    return true;
}
bool Application::setProperty(const NodeId& nodeId, const std::string& name, Json value) {
    return impl_ && impl_->initialized &&
           impl_->document.setProperty(nodeId, name, std::move(value));
}
bool Application::removeProperty(const NodeId& nodeId, const std::string& name) {
    return impl_ && impl_->initialized && impl_->document.removeProperty(nodeId, name);
}
bool Application::setLayout(const NodeId& nodeId, Json layout) {
    return impl_ && impl_->initialized && impl_->document.setLayout(nodeId, std::move(layout));
}
bool Application::insertNode(
    const std::string& pageId,
    const std::string& layerId,
    const NodeId& parentId,
    NodeData node) {
    return impl_ && impl_->initialized &&
           impl_->document.insertNode(pageId, layerId, parentId, std::move(node));
}
bool Application::removeNode(const NodeId& nodeId) {
    return impl_ && impl_->initialized && impl_->document.removeNode(nodeId);
}
bool Application::setNodeType(const NodeId& nodeId, std::string type) {
    return impl_ && impl_->initialized && impl_->document.setNodeType(nodeId, std::move(type));
}
bool Application::moveNode(
    const NodeId& nodeId,
    const std::string& targetPageId,
    const std::string& targetLayerId,
    const NodeId& targetParentId,
    std::size_t index) {
    return impl_ && impl_->initialized && impl_->document.moveNode(
        nodeId, targetPageId, targetLayerId, targetParentId, index);
}
bool Application::insertLayer(const std::string& pageId, LayerData layer, std::size_t index) {
    return impl_ && impl_->initialized &&
           impl_->document.insertLayer(pageId, std::move(layer), index);
}
bool Application::removeLayer(const std::string& pageId, const std::string& layerId) {
    return impl_ && impl_->initialized && impl_->document.removeLayer(pageId, layerId);
}
bool Application::moveLayer(const std::string& pageId, const std::string& layerId, std::size_t index) {
    return impl_ && impl_->initialized && impl_->document.moveLayer(pageId, layerId, index);
}
bool Application::setLayerZIndex(const std::string& pageId, const std::string& layerId, int zIndex) {
    return impl_ && impl_->initialized && impl_->document.setLayerZIndex(pageId, layerId, zIndex);
}
bool Application::setLayerClip(const std::string& pageId, const std::string& layerId, bool clip) {
    return impl_ && impl_->initialized && impl_->document.setLayerClip(pageId, layerId, clip);
}
bool Application::setLayerLayout(const std::string& pageId, const std::string& layerId, Json layout) {
    return impl_ && impl_->initialized && impl_->document.setLayerLayout(pageId, layerId, std::move(layout));
}
bool Application::initialize() { return impl_ && impl_->initialize(); }
int Application::run() {
    if (!initialize()) {
        Logger::flush();
        return 1;
    }
    int frames = 0;
    while (!shouldClose() && (impl_->config.maxFrames < 0 || frames < impl_->config.maxFrames)) {
        pollEvents();
        update();
        if (render()) ++frames;
    }
    shutdown();
    Logger::flush();
    return 0;
}
void Application::pollEvents() {
    if (!impl_ || !impl_->initialized) return;
    impl_->window.pollEvents();
}
void Application::update() {
    if (!impl_ || !impl_->initialized) return;
    // Apply queued API edits first, then safely replace the tree if a stable JSON
    // file change has been observed. Both operations happen before input traversal.
    impl_->synchronize();
    impl_->pollJsonHotReload();
    impl_->input.update(*impl_->runtime.root, impl_->window.input());
    impl_->window.input().endFrame();
}
bool Application::render() {
    if (!impl_ || !impl_->initialized) return false;
    // A click callback may have queued edits; apply them after input traversal has ended.
    impl_->synchronize();
    impl_->window.makeCurrent();
    if (!impl_->renderer.beginFrame(impl_->window.framebufferWidth(), impl_->window.framebufferHeight(),
                                    impl_->window.contentScale())) return false;
    impl_->renderer.clear(pageBackground(*impl_->page));
    Font* font = impl_->fonts.find("default");
    renderWidgetTree(*impl_->runtime.root, impl_->renderer, font);
    impl_->renderer.endFrame();
    impl_->window.swapBuffers();
    return true;
}
bool Application::shouldClose() const { return !impl_ || !impl_->initialized || impl_->closeRequested || impl_->window.shouldClose(); }
void Application::requestClose() { if (impl_) impl_->closeRequested = true; }
void Application::shutdown() { if (impl_) impl_->shutdown(); }
bool Application::isInitialized() const { return impl_ && impl_->initialized; }
const std::string& Application::lastError() const {
    static const std::string empty;
    return impl_ ? impl_->error : empty;
}

} // namespace tuneui
