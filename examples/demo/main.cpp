#include <tuneui/document/Document.h>
#include <tuneui/platform/Window.h>
#include <tuneui/render/Renderer.h>
#include <tuneui/render/Font.h>
#include <tuneui/ui/Widget.h>
#include <tuneui/ui/InputDispatcher.h>
#include <tuneui/widgets/WidgetFactory.h>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace {

struct Options {
    std::filesystem::path project = std::filesystem::path(TUNEUI_SOURCE_DIR) / "examples/demo/ui/project.json";
    int maxFrames = -1;
    std::filesystem::path font = "C:/Windows/Fonts/segoeui.ttf";
};

bool parseOptions(int argc, char** argv, Options& options) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--project" && i + 1 < argc) {
            options.project = argv[++i];
        } else if (arg == "--font" && i + 1 < argc) {
            options.font = argv[++i];
        } else if (arg == "--frames" && i + 1 < argc) {
            try {
                options.maxFrames = std::stoi(argv[++i]);
            } catch (...) {
                std::cerr << "Invalid value for --frames\n";
                return false;
            }
            if (options.maxFrames < 1) {
                std::cerr << "--frames must be a positive integer\n";
                return false;
            }
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "TuneUI demo\n"
                      << "  --project <path>  Project manifest (default: examples/demo/ui/project.json)\n"
                      << "  --font <path>     TrueType font file (default: Windows Segoe UI)\n"
                      << "  --frames <count>  Exit after N frames (for smoke tests)\n";
            std::exit(EXIT_SUCCESS);
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << '\n';
            return false;
        }
    }
    return true;
}

tuneui::Color readBackground(const tuneui::PageData& page) {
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

} // namespace

int main(int argc, char** argv) {
    Options options;
    if (!parseOptions(argc, argv, options)) return EXIT_FAILURE;

    tuneui::UIDocument document;
    if (!document.load(options.project)) {
        std::cerr << "Failed to load TuneUI project: " << options.project << '\n';
        for (const auto& error : document.errors()) {
            std::cerr << "  " << error.message;
            if (!error.file.empty()) std::cerr << " [" << error.file.string() << ']';
            if (!error.pointer.empty()) std::cerr << " " << error.pointer;
            std::cerr << '\n';
        }
        return EXIT_FAILURE;
    }

    const std::string pageId = document.data().startupPage.empty()
        ? document.data().pages.front().id
        : document.data().startupPage;
    const tuneui::PageData* page = document.findPage(pageId);
    if (!page) {
        std::cerr << "Startup page not found: " << pageId << '\n';
        return EXIT_FAILURE;
    }

    tuneui::WidgetRegistry registry;
    tuneui::registerBuiltinWidgets(registry);
    tuneui::WidgetFactory factory(registry);
    tuneui::RuntimeTree runtime = factory.create(document, pageId);
    if (!runtime.valid()) {
        std::cerr << "Failed to create runtime widget tree:\n";
        for (const auto& error : runtime.errors()) std::cerr << "  " << error << '\n';
        return EXIT_FAILURE;
    }

    const int designWidth = document.data().designSize[0].get<int>();
    const int designHeight = document.data().designSize[1].get<int>();

    // Declaration order matters: Renderer must be destroyed before Window,
    // because its OpenGL resources belong to the Window's context.
    tuneui::Window window;
    if (!window.init(designWidth, designHeight, document.data().name + " - TuneUI")) {
        std::cerr << "Failed to create the GLFW/OpenGL window\n";
        return EXIT_FAILURE;
    }
    window.setVSync(true);

    tuneui::Renderer renderer;
    if (!renderer.init()) {
        std::cerr << "Failed to initialize TuneUI renderer\n";
        return EXIT_FAILURE;
    }

    // Font atlases are GL textures, so the manager is declared after Renderer
    // and is destroyed before the window/context.
    tuneui::FontManager fonts;
    if (!fonts.load("default", options.font.string(), 24.0f)) {
        std::cerr << "Warning: could not load font '" << options.font
                  << "'; rendering widget backgrounds without text.\n";
    }

    std::cout << "Loaded project: " << document.data().name << '\n'
              << "Page: " << pageId << " | Runtime nodes: " << runtime.nodes.size() << '\n';

    tuneui::InputDispatcher inputDispatcher;
    for (const auto& [nodeId, widget] : runtime.nodes) {
        if (widget != nullptr && widget->type() == "Button") {
            widget->setOnClick([nodeId]() {
                std::cout << "Button clicked: " << nodeId << '\n';
            });
        }
    }

    int renderedFrames = 0;
    while (!window.shouldClose() &&
           (options.maxFrames < 0 || renderedFrames < options.maxFrames)) {
        window.pollEvents();
        inputDispatcher.update(*runtime.root, window.input());
        window.makeCurrent();

        if (renderer.beginFrame(window.framebufferWidth(), window.framebufferHeight(),
                                window.contentScale())) {
            renderer.clear(readBackground(*page));
            tuneui::renderWidgetTree(*runtime.root, renderer, fonts.find("default"));
            renderer.endFrame();
            window.swapBuffers();
            ++renderedFrames;
        }

        window.input().endFrame();
    }

    renderer.shutdown();
    return EXIT_SUCCESS;
}
