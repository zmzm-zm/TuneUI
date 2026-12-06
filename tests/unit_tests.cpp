// Pure (no window, no GL) GoogleTest unit tests for the layers Stage 2 builds on.
// Registered with CTest as individual tests via gtest_discover_tests().

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

#include <tuneui/platform/InputState.h>
#include <tuneui/ui/InputDispatcher.h>
#include <tuneui/ui/Layout.h>
#include <tuneui/ui/Widget.h>
#include <tuneui/render/Math.h>
#include <tuneui/widgets/WidgetRegistry.h>
#include <tuneui/widgets/WidgetFactory.h>

namespace tuneui {
namespace {

constexpr int KeyA = 65; // GLFW_KEY_A

using ModifierMask = unsigned;

ModifierMask mask(Modifier bit) {
    return static_cast<ModifierMask>(bit);
}

} // namespace

// ---------------------------------------------------------------------------
// InputState
// ---------------------------------------------------------------------------

TEST(InputState, InitialStateIsEmpty) {
    InputState input;

    EXPECT_DOUBLE_EQ(input.mouseX(), 0.0);
    EXPECT_DOUBLE_EQ(input.mouseY(), 0.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaX(), 0.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaY(), 0.0);
    EXPECT_DOUBLE_EQ(input.scrollX(), 0.0);
    EXPECT_DOUBLE_EQ(input.scrollY(), 0.0);
    EXPECT_TRUE(input.textInput().empty());

    EXPECT_FALSE(input.mouseDown(MouseButton::Left));
    EXPECT_FALSE(input.mousePressed(MouseButton::Left));
    EXPECT_FALSE(input.mouseReleased(MouseButton::Left));
    EXPECT_FALSE(input.keyDown(KeyA));
    EXPECT_FALSE(input.keyPressed(KeyA));
    EXPECT_FALSE(input.keyReleased(KeyA));
    EXPECT_FALSE(input.keyRepeated(KeyA));

    EXPECT_EQ(input.modifiers(), 0u);
    EXPECT_FALSE(input.focusLost());
    EXPECT_FALSE(input.cursorInside());
}

TEST(InputState, FirstMousePositionHasZeroDelta) {
    InputState input;

    input.onMouseMove(10.0, 20.0);
    EXPECT_DOUBLE_EQ(input.mouseX(), 10.0);
    EXPECT_DOUBLE_EQ(input.mouseY(), 20.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaX(), 0.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaY(), 0.0);

    // Moves within one frame accumulate into one delta.
    input.onMouseMove(15.0, 18.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaX(), 5.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaY(), -2.0);
}

TEST(InputState, EndFrameClearsDeltaButKeepsPosition) {
    InputState input;
    input.onMouseMove(10.0, 20.0);
    input.onMouseMove(15.0, 18.0);

    input.endFrame();
    EXPECT_DOUBLE_EQ(input.mouseDeltaX(), 0.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaY(), 0.0);
    EXPECT_DOUBLE_EQ(input.mouseX(), 15.0);
    EXPECT_DOUBLE_EQ(input.mouseY(), 18.0);

    input.onMouseMove(12.0, 21.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaX(), -3.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaY(), 3.0);
}

TEST(InputState, CursorEnterSuppressesTheJumpDelta) {
    InputState input;
    input.onMouseMove(10.0, 20.0);
    input.onMouseMove(15.0, 18.0);
    input.endFrame();

    input.onCursorEnter(false);
    EXPECT_FALSE(input.cursorInside());
    input.onCursorEnter(true);
    EXPECT_TRUE(input.cursorInside());

    input.onMouseMove(200.0, 200.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaX(), 0.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaY(), 0.0);

    input.onMouseMove(205.0, 201.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaX(), 5.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaY(), 1.0);
}

TEST(InputState, MouseButtonEdgesAndInvalidButtons) {
    InputState input;
    const auto left = MouseButton::Left;

    input.onMouseButton(left, true);
    EXPECT_TRUE(input.mouseDown(left));
    EXPECT_TRUE(input.mousePressed(left));
    EXPECT_FALSE(input.mouseReleased(left));

    // A repeated press while already held must not add another edge.
    input.onMouseButton(left, true);
    EXPECT_TRUE(input.mousePressed(left));

    input.endFrame();
    EXPECT_TRUE(input.mouseDown(left));
    EXPECT_FALSE(input.mousePressed(left));
    EXPECT_FALSE(input.mouseReleased(left));

    input.onMouseButton(left, false);
    EXPECT_FALSE(input.mouseDown(left));
    EXPECT_TRUE(input.mouseReleased(left));
    EXPECT_FALSE(input.mousePressed(left));

    input.endFrame();
    EXPECT_FALSE(input.mouseReleased(left));

    // Buttons are independent.
    input.onMouseButton(MouseButton::Right, true);
    EXPECT_TRUE(input.mouseDown(MouseButton::Right));
    EXPECT_FALSE(input.mouseDown(left));
    input.onMouseButton(MouseButton::Right, false);

    // Out-of-range button values are ignored rather than writing out of bounds.
    input.onMouseButton(static_cast<MouseButton>(42), true);
    EXPECT_FALSE(input.mouseDown(static_cast<MouseButton>(42)));
    EXPECT_EQ(static_cast<int>(MouseButton::Count), 8);
    EXPECT_EQ(MouseButtonCount, 8u);
}

TEST(InputState, KeyEdgesAndOutOfRangeKeys) {
    InputState input;

    input.onKey(KeyA, true);
    EXPECT_TRUE(input.keyDown(KeyA));
    EXPECT_TRUE(input.keyPressed(KeyA));
    EXPECT_FALSE(input.keyReleased(KeyA));

    input.endFrame();
    EXPECT_TRUE(input.keyDown(KeyA));
    EXPECT_FALSE(input.keyPressed(KeyA));

    input.onKey(KeyA, false);
    EXPECT_FALSE(input.keyDown(KeyA));
    EXPECT_TRUE(input.keyReleased(KeyA));

    input.endFrame();
    EXPECT_FALSE(input.keyReleased(KeyA));

    // Independent keys.
    input.onKey(32 /* space */, true);
    EXPECT_TRUE(input.keyDown(32));
    EXPECT_FALSE(input.keyDown(KeyA));
    input.onKey(32, false);

    // Out-of-range values are ignored (table has KeyTableSize entries).
    input.onKey(-1, true);
    input.onKey(9999, true);
    EXPECT_FALSE(input.keyDown(-1));
    EXPECT_FALSE(input.keyDown(9999));
    EXPECT_GT(KeyTableSize, 348u); // must cover GLFW_KEY_LAST
}

TEST(InputState, KeyRepeatIsNotAPressEdge) {
    InputState input;

    input.onKey(KeyA, true, 0, false);
    EXPECT_TRUE(input.keyDown(KeyA));
    EXPECT_TRUE(input.keyPressed(KeyA));
    EXPECT_FALSE(input.keyRepeated(KeyA));

    // Consume the press edge first; a repeat must not recreate it.
    input.endFrame();
    input.onKey(KeyA, true, 0, true);
    EXPECT_TRUE(input.keyDown(KeyA));
    EXPECT_FALSE(input.keyPressed(KeyA));
    EXPECT_TRUE(input.keyRepeated(KeyA));

    input.endFrame();
    EXPECT_TRUE(input.keyDown(KeyA));
    EXPECT_FALSE(input.keyRepeated(KeyA));

    input.onKey(KeyA, false, 0, false);
    EXPECT_FALSE(input.keyDown(KeyA));
    EXPECT_TRUE(input.keyReleased(KeyA));
}

TEST(InputState, ModifiersFollowTheLatestEvent) {
    InputState input;

    input.onKey(KeyA, true, mask(Modifier::Shift), false);
    EXPECT_TRUE(input.modifier(Modifier::Shift));
    EXPECT_FALSE(input.modifier(Modifier::Control));

    input.onMouseButton(MouseButton::Left, true, mask(Modifier::Control));
    EXPECT_TRUE(input.modifier(Modifier::Control));
    EXPECT_FALSE(input.modifier(Modifier::Shift));

    input.setModifiers(mask(Modifier::Alt) | mask(Modifier::Super));
    EXPECT_TRUE(input.modifier(Modifier::Alt));
    EXPECT_TRUE(input.modifier(Modifier::Super));
    EXPECT_EQ(input.modifiers(), mask(Modifier::Alt) | mask(Modifier::Super));
}

TEST(InputState, FocusLossReleasesHeldInputAndClearsTransientState) {
    InputState input;
    const auto left = MouseButton::Left;

    input.onKey(KeyA, true, mask(Modifier::Shift), false);
    input.onMouseButton(left, true, mask(Modifier::Control));
    input.onChar(0x4E2D);
    input.onScroll(1.5, -2.0);

    input.onFocusLost();
    EXPECT_TRUE(input.focusLost());
    EXPECT_FALSE(input.keyDown(KeyA));
    EXPECT_TRUE(input.keyReleased(KeyA));
    EXPECT_FALSE(input.mouseDown(left));
    EXPECT_TRUE(input.mouseReleased(left));
    EXPECT_EQ(input.modifiers(), 0u);
    EXPECT_TRUE(input.textInput().empty());
    EXPECT_DOUBLE_EQ(input.scrollX(), 0.0);
    EXPECT_DOUBLE_EQ(input.scrollY(), 0.0);

    input.endFrame();
    EXPECT_FALSE(input.focusLost());

    // The first move after focus loss is a delta reset, not a jump.
    input.onMouseMove(300.0, 300.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaX(), 0.0);
    EXPECT_DOUBLE_EQ(input.mouseDeltaY(), 0.0);
}

TEST(InputState, TextInputEncodesUtf8AndRejectsInvalidCodepoints) {
    InputState input;

    input.onChar('A');
    input.onChar(0xD800);   // lone surrogate: rejected
    input.onChar(0x110000); // beyond Unicode: rejected
    input.onChar(0x00E9);   // é -> C3 A9
    input.onChar(0x4E2D);   // 中 -> E4 B8 AD
    input.onChar(0x1F600);  // 😀 -> F0 9F 98 80

    EXPECT_EQ(input.textInput(),
              std::string("A\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80"));

    input.endFrame();
    EXPECT_TRUE(input.textInput().empty());
}

TEST(InputState, ScrollAccumulatesAndResets) {
    InputState input;

    input.onScroll(1.0, 2.0);
    input.onScroll(0.5, -1.0);
    EXPECT_DOUBLE_EQ(input.scrollX(), 1.5);
    EXPECT_DOUBLE_EQ(input.scrollY(), 1.0);

    input.endFrame();
    EXPECT_DOUBLE_EQ(input.scrollX(), 0.0);
    EXPECT_DOUBLE_EQ(input.scrollY(), 0.0);
}

// ---------------------------------------------------------------------------
// Math
// ---------------------------------------------------------------------------

TEST(MathRect, NormalizeRectFlipsNegativeSizes) {
    const Rect normalized =
        normalizeRect({110.0f, 60.0f, -100.0f, -50.0f});
    EXPECT_FLOAT_EQ(normalized.x, 10.0f);
    EXPECT_FLOAT_EQ(normalized.y, 10.0f);
    EXPECT_FLOAT_EQ(normalized.width, 100.0f);
    EXPECT_FLOAT_EQ(normalized.height, 50.0f);
}

TEST(MathRect, IntersectionAndDisjointCases) {
    const Rect a{10.0f, 10.0f, 100.0f, 50.0f};

    Rect out{};
    ASSERT_TRUE(intersectRects(a, {50.0f, 0.0f, 100.0f, 100.0f}, out));
    EXPECT_FLOAT_EQ(out.x, 50.0f);
    EXPECT_FLOAT_EQ(out.y, 10.0f);
    EXPECT_FLOAT_EQ(out.width, 60.0f);
    EXPECT_FLOAT_EQ(out.height, 50.0f);

    EXPECT_FALSE(intersectRects(a, {200.0f, 200.0f, 10.0f, 10.0f}, out));
    EXPECT_FALSE(intersectRects(a, {a.x + a.width, 10.0f, 1.0f, 1.0f}, out));
    EXPECT_FALSE(intersectRects({0.0f, 0.0f, NAN, 10.0f}, a, out));

    // Negative sizes are normalized before intersecting.
    ASSERT_TRUE(intersectRects(a, {150.0f, 60.0f, -100.0f, -50.0f}, out));
    EXPECT_FLOAT_EQ(out.x, 50.0f);
    EXPECT_FLOAT_EQ(out.y, 10.0f);
    EXPECT_FLOAT_EQ(out.width, 60.0f);
    EXPECT_FLOAT_EQ(out.height, 50.0f);
}

TEST(MathRect, ContainsUsesOuterAndInnerInTheRightOrder) {
    const Rect outer{10.0f, 10.0f, 100.0f, 50.0f};
    const Rect inner{20.0f, 20.0f, 10.0f, 10.0f};

    EXPECT_TRUE(rectContains(outer, inner));
    EXPECT_FALSE(rectContains(inner, outer));
    EXPECT_FALSE(rectContains(outer, {5.0f, 20.0f, 10.0f, 10.0f}));
    EXPECT_FALSE(rectContains({0.0f, 0.0f, NAN, 10.0f}, inner));

    // Equal rects contain each other; this is the "clip covers the page" case.
    EXPECT_TRUE(rectContains(outer, outer));
}

TEST(MathRect, EqualityEmptinessAndFiniteChecks) {
    const Rect a{10.0f, 10.0f, 100.0f, 50.0f};
    const Rect normalized = normalizeRect({110.0f, 60.0f, -100.0f, -50.0f});

    EXPECT_TRUE(rectsEqual(a, {10.0f, 10.0f, 100.0f, 50.0f}));
    EXPECT_TRUE(rectsEqual(a, normalized));
    EXPECT_TRUE(rectEmpty({0.0f, 0.0f, 0.0f, 10.0f}));
    EXPECT_TRUE(rectEmpty({0.0f, 0.0f, 10.0f, 0.0f}));
    EXPECT_FALSE(rectEmpty(a));
    EXPECT_TRUE(isFiniteRect(a));
    EXPECT_FALSE(isFiniteRect({0.0f, 0.0f, INFINITY, 1.0f}));
    EXPECT_FALSE(isFiniteRect({NAN, 0.0f, 1.0f, 1.0f}));
}

TEST(MathRect, OrthoPixelsMapsTopLeftAndBottomRight) {
    const glm::mat4 matrix = orthoPixels(800.0f, 600.0f);

    const glm::vec4 topLeft = matrix * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    const glm::vec4 bottomRight = matrix * glm::vec4(800.0f, 600.0f, 0.0f, 1.0f);
    const glm::vec4 center = matrix * glm::vec4(400.0f, 300.0f, 0.0f, 1.0f);

    EXPECT_FLOAT_EQ(topLeft.x, -1.0f);
    EXPECT_FLOAT_EQ(topLeft.y, 1.0f);
    EXPECT_FLOAT_EQ(bottomRight.x, 1.0f);
    EXPECT_FLOAT_EQ(bottomRight.y, -1.0f);
    EXPECT_NEAR(center.x, 0.0f, 1e-5f);
    EXPECT_NEAR(center.y, 0.0f, 1e-5f);

    // dpiScale = 2: a 1600x1200 framebuffer is an 800x600 logical canvas.
    const glm::mat4 dpi = orthoPixels(1600.0f, 1200.0f, 2.0f);
    const glm::vec4 dpiTopLeft = dpi * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    const glm::vec4 dpiBottomRight =
        dpi * glm::vec4(800.0f, 600.0f, 0.0f, 1.0f);
    EXPECT_FLOAT_EQ(dpiTopLeft.x, -1.0f);
    EXPECT_FLOAT_EQ(dpiTopLeft.y, 1.0f);
    EXPECT_FLOAT_EQ(dpiBottomRight.x, 1.0f);
    EXPECT_FLOAT_EQ(dpiBottomRight.y, -1.0f);

    // Degenerate sizes fall back to identity instead of producing NaNs.
    EXPECT_EQ(orthoPixels(0.0f, 600.0f), glm::mat4(1.0f));
    EXPECT_EQ(orthoPixels(800.0f, 600.0f, 0.0f), glm::mat4(1.0f));
}


// ---------------------------------------------------------------------------
// InputDispatcher
// ---------------------------------------------------------------------------

TEST(InputDispatcher, HoverAndClickOnlyOnReleaseInsideButton) {
    Widget root("Page", "root");
    root.layoutStyle().bounds = Rect{0, 0, 200, 100};
    auto button = std::make_unique<Widget>("Button", "ok");
    button->layoutStyle().bounds = Rect{20, 20, 80, 30};
    Widget& buttonRef = root.addChild(std::move(button));
    LayoutEngine::calculate(root);

    int clicks = 0;
    buttonRef.setOnClick([&] { ++clicks; });

    InputState input;
    input.onCursorEnter(true);
    input.onMouseMove(40, 30);
    InputDispatcher dispatcher;
    dispatcher.update(root, input);
    EXPECT_TRUE(buttonRef.isHovered());

    input.onMouseButton(MouseButton::Left, true);
    dispatcher.update(root, input);
    EXPECT_TRUE(buttonRef.isPressed());
    EXPECT_EQ(clicks, 0);

    input.endFrame();
    input.onMouseButton(MouseButton::Left, false);
    dispatcher.update(root, input);
    EXPECT_FALSE(buttonRef.isPressed());
    EXPECT_EQ(clicks, 1);
}

TEST(InputDispatcher, DraggingOutsideDoesNotActivateButton) {
    Widget root("Page", "root");
    root.layoutStyle().bounds = Rect{0, 0, 200, 100};
    auto button = std::make_unique<Widget>("Button", "ok");
    button->layoutStyle().bounds = Rect{20, 20, 80, 30};
    Widget& buttonRef = root.addChild(std::move(button));
    LayoutEngine::calculate(root);

    int clicks = 0;
    buttonRef.setOnClick([&] { ++clicks; });
    InputState input;
    input.onCursorEnter(true);
    input.onMouseMove(40, 30);
    InputDispatcher dispatcher;
    dispatcher.update(root, input);
    input.onMouseButton(MouseButton::Left, true);
    dispatcher.update(root, input);
    input.endFrame();
    input.onMouseMove(180, 80);
    input.onMouseButton(MouseButton::Left, false);
    dispatcher.update(root, input);
    EXPECT_EQ(clicks, 0);
    EXPECT_FALSE(buttonRef.isPressed());
}

TEST(InputDispatcher, DisabledButtonCannotBeHoveredOrClicked) {
    Widget root("Page", "root");
    root.layoutStyle().bounds = Rect{0, 0, 200, 100};
    auto button = std::make_unique<Widget>("Button", "ok");
    button->layoutStyle().bounds = Rect{20, 20, 80, 30};
    button->setEnabled(false);
    Widget& buttonRef = root.addChild(std::move(button));
    LayoutEngine::calculate(root);

    int clicks = 0;
    buttonRef.setOnClick([&] { ++clicks; });
    InputState input;
    input.onCursorEnter(true);
    input.onMouseMove(40, 30);
    InputDispatcher dispatcher;
    dispatcher.update(root, input);
    EXPECT_FALSE(buttonRef.isHovered());
    input.onMouseButton(MouseButton::Left, true);
    dispatcher.update(root, input);
    input.endFrame();
    input.onMouseButton(MouseButton::Left, false);
    dispatcher.update(root, input);
    EXPECT_EQ(clicks, 0);
}

} // namespace tuneui

// ---------------------------------------------------------------------------
// UIDocument (JSON document model; does not require a graphics context)
// ---------------------------------------------------------------------------

#include <chrono>
#include <filesystem>
#include <fstream>
#include <tuneui/document/Document.h>

namespace {
class TemporaryProject {
public:
    TemporaryProject() {
        // Some Windows/CLion environments expose TEMP but deny creating files
        // beneath it. Use the test process working directory instead, which is
        // already a writable build directory, and give each fixture a unique
        // name so parallel test processes do not collide.
        const auto nonce = std::chrono::steady_clock::now()
                               .time_since_epoch()
                               .count();
        root = std::filesystem::current_path() /
               ("tuneui_document_test_" + std::to_string(nonce));
        std::filesystem::create_directories(root / "pages");
        std::ofstream page(root / "pages/main.json");
        page << R"({"id":"main","layers":[{"id":"content","children":[{"id":"heading","type":"Label","layout":{"mode":"absolute","position":[10,10],"size":[200,40]},"properties":{"text":"Hello"}}]}]})";
        std::ofstream project(root / "project.json");
        project << R"({"format":"tuneui","version":1,"name":"Test","designSize":[1280,720],"pages":[{"id":"main","source":"pages/main.json"}],"startupPage":"main"})";
    }
    ~TemporaryProject() { std::error_code ec; std::filesystem::remove_all(root, ec); }
    std::filesystem::path root;
};
}

TEST(UIDocument, LoadsProjectAndPageFiles) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json")) << (document.errors().empty() ? "" : document.errors().front().message);
    ASSERT_EQ(document.data().pages.size(), 1u);
    ASSERT_NE(document.findNode("heading"), nullptr);
    EXPECT_EQ(document.findNode("heading")->properties["text"], "Hello");
}

TEST(UIDocument, MutationsCreateRevisionAndChangeSet) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));
    EXPECT_TRUE(document.setProperty("heading", "text", "Updated"));
    EXPECT_EQ(document.revision(), 1u);
    ASSERT_EQ(document.lastChangeSet().changes.size(), 1u);
    EXPECT_EQ(document.lastChangeSet().changes.front().kind, tuneui::ChangeSet::Kind::PropertyChanged);
}

TEST(UIDocument, AccumulatesChangesUntilTheyAreConsumed) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    ASSERT_TRUE(document.setProperty("heading", "text", "Updated"));
    const tuneui::Json newLayout = {
        {"mode", "absolute"},
        {"position", tuneui::Json::array({20, 30})},
        {"size", tuneui::Json::array({240, 48})}
    };
    ASSERT_TRUE(document.setLayout("heading", newLayout));
    ASSERT_TRUE(document.removeProperty("heading", "text"));

    EXPECT_EQ(document.revision(), 3u);
    ASSERT_EQ(document.pendingChangeSet().changes.size(), 3u);
    EXPECT_EQ(document.pendingChangeSet().changes[0].kind, tuneui::ChangeSet::Kind::PropertyChanged);
    EXPECT_EQ(document.pendingChangeSet().changes[1].kind, tuneui::ChangeSet::Kind::LayoutChanged);
    EXPECT_EQ(document.pendingChangeSet().changes[2].kind, tuneui::ChangeSet::Kind::PropertyRemoved);

    const tuneui::ChangeSet consumed = document.takeChangeSet();
    EXPECT_EQ(consumed.revision, 3u);
    EXPECT_EQ(consumed.changes.size(), 3u);
    EXPECT_TRUE(document.pendingChangeSet().empty());
    EXPECT_TRUE(document.takeChangeSet().empty());
    EXPECT_EQ(document.revision(), 3u);
}

TEST(UIDocument, ClearChangeSetRequiresTheMatchingRevision) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    ASSERT_TRUE(document.setProperty("heading", "text", "Updated"));
    EXPECT_FALSE(document.clearChangeSet(0));
    EXPECT_FALSE(document.pendingChangeSet().empty());

    ASSERT_TRUE(document.setLayout(
        "heading",
        tuneui::Json{{"position", tuneui::Json::array({20, 30})}}));
    EXPECT_FALSE(document.clearChangeSet(1));
    ASSERT_EQ(document.pendingChangeSet().changes.size(), 2u);

    EXPECT_TRUE(document.clearChangeSet(2));
    EXPECT_TRUE(document.pendingChangeSet().empty());
}

TEST(UIDocument, RemovePropertyRejectsMissingNodeOrProperty) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    EXPECT_FALSE(document.removeProperty("missing", "text"));
    EXPECT_FALSE(document.removeProperty("heading", "missing"));
    EXPECT_EQ(document.revision(), 0u);
    EXPECT_TRUE(document.lastChangeSet().empty());
}

TEST(UIDocument, RejectsProjectPathTraversal) {
    TemporaryProject project;
    std::ofstream out(project.root / "project.json", std::ios::trunc);
    out << R"({"format":"tuneui","version":1,"name":"Test","designSize":[1280,720],"pages":[{"id":"main","source":"../outside.json"}],"startupPage":"main"})";
    out.close();
    tuneui::UIDocument document;
    EXPECT_FALSE(document.load(project.root / "project.json"));
    ASSERT_FALSE(document.errors().empty());
}


// ---------------------------------------------------------------------------
// WidgetRegistry / WidgetFactory
// ---------------------------------------------------------------------------

TEST(Widget, RemovesPropertiesAndInvalidatesAffectedState) {
    tuneui::Widget widget("Label", "label");
    widget.setProperty("text", std::string("Hello"), true, false);
    widget.clearPaintDirty();

    EXPECT_NE(widget.property("text"), nullptr);
    EXPECT_TRUE(widget.removeProperty("text"));
    EXPECT_EQ(widget.property("text"), nullptr);
    EXPECT_TRUE(widget.isPaintDirty());
    EXPECT_FALSE(widget.removeProperty("text"));

    widget.setProperty("fontSize", 16.0, true, true);
    tuneui::LayoutEngine::calculate(widget);
    EXPECT_FALSE(widget.isLayoutDirty());

    EXPECT_TRUE(widget.removeProperty("fontSize"));
    EXPECT_TRUE(widget.isLayoutDirty());
}

TEST(WidgetRegistry, RegistersAndFindsWidgetDescriptors) {
    tuneui::WidgetRegistry registry;
    tuneui::registerBuiltinWidgets(registry);

    const auto* label = registry.find("Label");
    ASSERT_NE(label, nullptr);
    EXPECT_EQ(label->type, "Label");
    ASSERT_NE(label->findProperty("text"), nullptr);
    EXPECT_EQ(label->findProperty("text")->type, tuneui::DescriptorValueType::String);
    EXPECT_NE(registry.find("Button"), nullptr);
    EXPECT_NE(registry.find("Panel"), nullptr);
    ASSERT_NE(registry.find("Panel")->findProperty("background"), nullptr);
    EXPECT_EQ(registry.find("Panel")->findProperty("background")->type,
              tuneui::DescriptorValueType::Color);
    ASSERT_NE(registry.find("Button")->findProperty("background"), nullptr);
    ASSERT_NE(registry.find("Label")->findProperty("fontSize"), nullptr);
    EXPECT_EQ(registry.find("Label")->findProperty("fontSize")->type,
              tuneui::DescriptorValueType::Number);
    ASSERT_NE(registry.find("Button")->findProperty("textColor"), nullptr);
    EXPECT_EQ(registry.find("Button")->findProperty("textColor")->type,
              tuneui::DescriptorValueType::Color);
    EXPECT_EQ(registry.find("Missing"), nullptr);
}

TEST(WidgetRegistry, RejectsInvalidAndDuplicateDescriptors) {
    tuneui::WidgetRegistry registry;
    tuneui::WidgetDescriptor invalid;
    invalid.type = "NoCreator";
    EXPECT_FALSE(registry.registerWidget(std::move(invalid)));

    tuneui::WidgetDescriptor duplicate;
    duplicate.type = "DuplicateProperties";
    duplicate.creator = [](const std::string& key) {
        return std::make_unique<tuneui::Widget>("DuplicateProperties", key);
    };
    duplicate.properties = {
        {"value", tuneui::DescriptorValueType::String},
        {"value", tuneui::DescriptorValueType::String}
    };
    EXPECT_FALSE(registry.registerWidget(std::move(duplicate)));

    tuneui::WidgetDescriptor valid;
    valid.type = "Custom";
    valid.creator = [](const std::string& key) {
        return std::make_unique<tuneui::Widget>("Custom", key);
    };
    ASSERT_TRUE(registry.registerWidget(std::move(valid)));
    EXPECT_FALSE(registry.registerWidget(tuneui::WidgetDescriptor{
        "Custom", {}, [](const std::string& key) {
            return std::make_unique<tuneui::Widget>("Custom", key);
        }
    }));
    EXPECT_TRUE(registry.unregisterWidget("Custom"));
    EXPECT_FALSE(registry.unregisterWidget("Custom"));
}

TEST(WidgetRegistry, ListsTypesInStableSortedOrder) {
    tuneui::WidgetRegistry registry;
    tuneui::registerBuiltinWidgets(registry);
    const auto types = registry.registeredTypes();
    ASSERT_EQ(types.size(), 3u);
    EXPECT_EQ(types[0], "Button");
    EXPECT_EQ(types[1], "Label");
    EXPECT_EQ(types[2], "Panel");
}

TEST(WidgetFactory, CreatesRuntimeTreeAndAppliesProperties) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    tuneui::WidgetRegistry registry;
    tuneui::registerBuiltinWidgets(registry);
    tuneui::WidgetFactory factory(registry);
    auto tree = factory.create(document, "main");

    ASSERT_TRUE(tree.valid()) << (tree.errors().empty() ? "" : tree.errors().front());
    ASSERT_NE(tree.root, nullptr);
    ASSERT_EQ(tree.nodes.size(), 1u);
    const auto* heading = tree.nodes.at("heading");
    ASSERT_NE(heading, nullptr);
    EXPECT_EQ(heading->type(), "Label");
    ASSERT_NE(heading->property("text"), nullptr);
    EXPECT_EQ(std::get<std::string>(heading->property("text")->value), "Hello");
    EXPECT_NE(heading->property("fontSize"), nullptr); // descriptor default
    ASSERT_NE(heading->property("textAlign"), nullptr);
    EXPECT_EQ(std::get<std::string>(heading->property("textAlign")->value), "left");
    EXPECT_EQ(heading->parent()->type(), "Layer");
    EXPECT_FLOAT_EQ(tree.root->layoutStyle().bounds.width, 1280.0f);
    EXPECT_FLOAT_EQ(tree.root->layoutStyle().bounds.height, 720.0f);
}

TEST(WidgetFactory, ReportsUnknownWidgetTypes) {
    TemporaryProject project;
    {
        std::ofstream page(project.root / "pages/main.json", std::ios::trunc);
        page << R"({"id":"main","layers":[{"id":"content","children":[{"id":"unknown","type":"NotRegistered","layout":{},"properties":{}}]}]})";
    }
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));
    tuneui::WidgetRegistry registry;
    tuneui::registerBuiltinWidgets(registry);
    tuneui::WidgetFactory factory(registry);

    auto tree = factory.create(document, "main");
    EXPECT_FALSE(tree.valid());
    EXPECT_EQ(tree.root, nullptr);
    ASSERT_FALSE(tree.errors().empty());
    EXPECT_NE(tree.errors().front().find("unknown widget type"), std::string::npos);
}

TEST(WidgetFactory, ReportsUnknownAndMismatchedProperties) {
    TemporaryProject project;
    {
        std::ofstream page(project.root / "pages/main.json", std::ios::trunc);
        page << R"({"id":"main","layers":[{"id":"content","children":[{"id":"heading","type":"Label","layout":{},"properties":{"notAProperty":1,"text":42}}]}]})";
    }
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));
    tuneui::WidgetRegistry registry;
    tuneui::registerBuiltinWidgets(registry);
    tuneui::WidgetFactory factory(registry);

    auto tree = factory.create(document, "main");
    EXPECT_FALSE(tree.valid());
    ASSERT_GE(tree.errors().size(), 2u);
    EXPECT_NE(tree.errors()[0].find("unknown property"), std::string::npos);
    EXPECT_NE(tree.errors()[1].find("invalid value type"), std::string::npos);
}

TEST(WidgetFactory, ReportsMissingPage) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));
    tuneui::WidgetRegistry registry;
    tuneui::registerBuiltinWidgets(registry);
    tuneui::WidgetFactory factory(registry);

    const auto tree = factory.create(document, "does-not-exist");
    EXPECT_FALSE(tree.valid());
    ASSERT_FALSE(tree.errors().empty());
    EXPECT_NE(tree.errors().front().find("Page not found"), std::string::npos);
}

// ---------------------------------------------------------------------------
// Additional document mutation / persistence regression tests
// ---------------------------------------------------------------------------

TEST(UIDocument, RepeatedIdenticalMutationsDoNotAdvanceRevision) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    ASSERT_TRUE(document.setProperty("heading", "text", "Hello"));
    EXPECT_EQ(document.revision(), 0u);
    EXPECT_TRUE(document.pendingChangeSet().empty());

    const tuneui::Json originalLayout = document.findNode("heading")->layout;
    ASSERT_TRUE(document.setLayout("heading", originalLayout));
    EXPECT_EQ(document.revision(), 0u);
    EXPECT_TRUE(document.pendingChangeSet().empty());
}

TEST(UIDocument, RejectsInvalidLayoutAndEmptyPropertyNamesWithoutMutation) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    EXPECT_FALSE(document.setProperty("heading", "", "ignored"));
    EXPECT_FALSE(document.setLayout("heading", tuneui::Json::array({1, 2})));
    EXPECT_FALSE(document.setLayout("missing", tuneui::Json::object()));
    EXPECT_EQ(document.revision(), 0u);
    EXPECT_TRUE(document.pendingChangeSet().empty());
}

TEST(UIDocument, InsertsNodeAtLayerRootAndUnderExistingParent) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    tuneui::NodeData rootNode;
    rootNode.id = "new-root";
    rootNode.type = "Panel";
    tuneui::NodeData nestedNode;
    nestedNode.id = "nested";
    nestedNode.type = "Label";

    ASSERT_TRUE(document.insertNode("main", "content", "", rootNode));
    ASSERT_TRUE(document.insertNode("main", "content", "heading", nestedNode));

    ASSERT_NE(document.findNode("new-root"), nullptr);
    ASSERT_NE(document.findNode("nested"), nullptr);
    ASSERT_EQ(document.findNode("heading")->children.size(), 1u);
    EXPECT_EQ(document.findNode("heading")->children.front().id, "nested");

    ASSERT_EQ(document.pendingChangeSet().changes.size(), 2u);
    EXPECT_EQ(document.pendingChangeSet().changes[0].kind, tuneui::ChangeSet::Kind::NodeInserted);
    EXPECT_EQ(document.pendingChangeSet().changes[0].nodeId, "new-root");
    EXPECT_EQ(document.pendingChangeSet().changes[1].kind, tuneui::ChangeSet::Kind::NodeInserted);
    EXPECT_EQ(document.pendingChangeSet().changes[1].nodeId, "nested");
}

TEST(UIDocument, RejectsInvalidInsertionsWithoutAdvancingRevision) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    tuneui::NodeData empty;
    EXPECT_FALSE(document.insertNode("main", "content", "", empty));

    tuneui::NodeData duplicate;
    duplicate.id = "heading";
    duplicate.type = "Label";
    EXPECT_FALSE(document.insertNode("main", "content", "", duplicate));

    tuneui::NodeData missingParent;
    missingParent.id = "orphan";
    missingParent.type = "Panel";
    EXPECT_FALSE(document.insertNode("main", "content", "missing-parent", missingParent));

    tuneui::NodeData duplicateNested;
    duplicateNested.id = "new-node";
    duplicateNested.type = "Panel";
    tuneui::NodeData duplicateChild;
    duplicateChild.id = "new-node";
    duplicateChild.type = "Label";
    duplicateNested.children.push_back(std::move(duplicateChild));
    EXPECT_FALSE(document.insertNode("main", "content", "", duplicateNested));

    EXPECT_EQ(document.revision(), 0u);
    EXPECT_TRUE(document.pendingChangeSet().empty());
}

TEST(UIDocument, RemovingNodeRemovesItsEntireSubtreeAndRecordsOneRemoval) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    tuneui::NodeData child;
    child.id = "child-to-remove";
    child.type = "Label";
    tuneui::NodeData grandchild;
    grandchild.id = "grandchild-to-remove";
    grandchild.type = "Label";
    child.children.push_back(std::move(grandchild));
    ASSERT_TRUE(document.insertNode("main", "content", "heading", std::move(child)));
    document.takeChangeSet();

    ASSERT_TRUE(document.removeNode("child-to-remove"));
    EXPECT_EQ(document.findNode("child-to-remove"), nullptr);
    EXPECT_EQ(document.findNode("grandchild-to-remove"), nullptr);
    ASSERT_EQ(document.pendingChangeSet().changes.size(), 1u);
    EXPECT_EQ(document.pendingChangeSet().changes.front().kind, tuneui::ChangeSet::Kind::NodeRemoved);
    EXPECT_EQ(document.pendingChangeSet().changes.front().nodeId, "child-to-remove");

    const auto revision = document.revision();
    EXPECT_FALSE(document.removeNode("does-not-exist"));
    EXPECT_EQ(document.revision(), revision);
    EXPECT_EQ(document.pendingChangeSet().changes.size(), 1u);
}

TEST(UIDocument, SaveAndReloadPreservesMutatedDocumentTree) {
    TemporaryProject project;
    tuneui::UIDocument document;
    ASSERT_TRUE(document.load(project.root / "project.json"));

    ASSERT_TRUE(document.setProperty("heading", "text", "Persisted"));
    tuneui::NodeData added;
    added.id = "saved-node";
    added.type = "Button";
    added.properties["text"] = "Save me";
    ASSERT_TRUE(document.insertNode("main", "content", "", std::move(added)));
    ASSERT_TRUE(document.save()) << (document.errors().empty() ? "" : document.errors().front().message);

    tuneui::UIDocument reloaded;
    ASSERT_TRUE(reloaded.load(project.root / "project.json"))
        << (reloaded.errors().empty() ? "" : reloaded.errors().front().message);
    ASSERT_NE(reloaded.findNode("heading"), nullptr);
    EXPECT_EQ(reloaded.findNode("heading")->properties.at("text"), "Persisted");
    ASSERT_NE(reloaded.findNode("saved-node"), nullptr);
    EXPECT_EQ(reloaded.findNode("saved-node")->properties.at("text"), "Save me");
}
