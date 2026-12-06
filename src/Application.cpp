#include <tuneui/Application.h>

#include <unordered_map>
#include <utility>

#include <tuneui/document/Document.h>
#include <tuneui/log/Logger.h>
#include <tuneui/platform/Window.h>
#include <tuneui/render/Font.h>
#include <tuneui/render/Renderer.h>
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
            return {
                value[0].get<float>(), value[1].get<float>(),
                value[2].get<float>(), value[3].get<float>()
            };
        }
        return {0.055f, 0.065f, 0.085f, 1.0f};
    }
}

struct Application::Impl {
    ApplicationConfig config;
    UIDocument document;
    WidgetRegistry registry;
    std::unique_ptr<WidgetFactory> factory;
    RuntimeTree runtime;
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
        const std::string pageId = data.startupPage.empty()? data.pages.front().id: data.startupPage;
        page = document.findPage(pageId);
        if (!page) {
            error = "Startup page not found: " + pageId;
            Logger::error("{}", error);
            return false;
        }

        registry = WidgetRegistry {};
        registerBuiltinWidgets(registry);
        for (const auto& descriptor : customWidgets) {
            if (!registry.registerWidget(descriptor)) {
                error = "Failed to register custom widget type: " + descriptor.type;
                Logger::error("{}", error);
                return false;
            }
        }
        factory = std::make_unique<WidgetFactory>(registry);
        runtime = factory->create(document, pageId);
        if (!runtime.valid()) {
            error = "Failed to create runtime widget tree:";
            for (const auto& item : runtime.errors()) error += "\n  " + item;
            runtime = {};
            Logger::error("{}", error);
            return false;
        }
        for (const auto& [id, handler] : clickHandlers) {
            if (auto it = runtime.nodes.find(id); it != runtime.nodes.end() && it->second) it->second->setOnClick(
                handler);
        }

        const int width = data.designSize.at(0).get<int>();
        const int height = data.designSize.at(1).get<int>();
        const std::string title = config.windowTitle.empty()? data.name: config.windowTitle;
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
                    if (!fonts.load(
                        "default",
                        (data.rootDirectory / resource.path).string(),
                        config.fontPixelHeight)) Logger::warn("Failed to load default font resource '{}'", resource.id);
                    break;
                }
            }
        }
        initialized = true;
        Logger::info("Application initialized for project '{}'", data.name);
        return true;
    }

    void shutdown() {
        if (window.isValid()) window.makeCurrent();
        fonts.clear();
        renderer.shutdown();
        runtime = {};
        factory.reset();
        page = nullptr;
        initialized = false;
    }
};

Application::Application()
: impl_(std::make_unique<Impl>()) {}

Application::Application(ApplicationConfig config)
: Application() {
    impl_->config = std::move(config);
}

Application::~Application() {
    shutdown();
}

Application::Application(Application&&) noexcept = default;
Application& Application::operator=(Application&&) noexcept = default;

void Application::setConfig(ApplicationConfig config) {
    if (!impl_) impl_ = std::make_unique<Impl>();
    if (impl_->initialized) shutdown();
    impl_->config = std::move(config);
}

const ApplicationConfig& Application::config() const {
    return impl_->config;
}

void Application::setOnClick(std::string id, ClickHandler handler) {
    if (!impl_) impl_ = std::make_unique<Impl>();
    auto [it, inserted] = impl_->clickHandlers.insert_or_assign(std::move(id), std::move(handler));
    (void)inserted;
    if (impl_->initialized) {
        if (auto widget = impl_->runtime.nodes.find(it->first); widget != impl_->runtime.nodes.end() && widget->
            second) widget->second->setOnClick(it->second);
    }
}

bool Application::registerWidget(WidgetDescriptor descriptor) {
    if (!impl_ || impl_->initialized || descriptor.type.empty() || !descriptor.creator) return false;
    impl_->customWidgets.push_back(std::move(descriptor));
    return true;
}

bool Application::initialize() {
    return impl_ && impl_->initialize();
}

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
    impl_->input.update(*impl_->runtime.root, impl_->window.input());
    impl_->window.input().endFrame();
}

bool Application::render() {
    if (!impl_ || !impl_->initialized) return false;
    impl_->window.makeCurrent();
    if (!impl_->renderer.beginFrame(
        impl_->window.framebufferWidth(),
        impl_->window.framebufferHeight(),
        impl_->window.contentScale()))
        return false;
    impl_->renderer.clear(pageBackground(*impl_->page));
    Font* font = impl_->fonts.find("default");
    renderWidgetTree(*impl_->runtime.root, impl_->renderer, font);
    impl_->renderer.endFrame();
    impl_->window.swapBuffers();
    return true;
}

bool Application::shouldClose() const {
    return !impl_ || !impl_->initialized || impl_->closeRequested || impl_->window.shouldClose();
}

void Application::requestClose() {
    if (impl_) impl_->closeRequested = true;
}

void Application::shutdown() {
    if (impl_) impl_->shutdown();
}

bool Application::isInitialized() const {
    return impl_ && impl_->initialized;
}

const std::string& Application::lastError() const {
    static const std::string empty;
    return impl_? impl_->error: empty;
}
} // namespace tuneui
