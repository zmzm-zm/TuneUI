#include <gtest/gtest.h>

#include <memory>

#include <tuneui/platform/InputState.h>
#include <tuneui/ui/InputDispatcher.h>
#include <tuneui/ui/Widget.h>

namespace tuneui {
namespace {

void moveToButton(InputState& input, InputDispatcher& dispatcher, Widget& root, double x, double y) {
    input.onCursorEnter(true);
    input.onMouseMove(x, y);
    dispatcher.update(root, input);
}

void clickCurrentPosition(InputState& input, InputDispatcher& dispatcher, Widget& root) {
    input.onMouseButton(MouseButton::Left, true);
    dispatcher.update(root, input);
    input.endFrame();
    input.onMouseButton(MouseButton::Left, false);
    dispatcher.update(root, input);
}

TEST(InputDispatcher, HighestZIndexReceivesPointerEvents) {
    Widget root{"Page", "root"};
    root.layoutStyle().bounds = Rect{0.0f, 0.0f, 200.0f, 100.0f};

    auto lower = std::make_unique<Widget>("Button", "lower");
    lower->layoutStyle().bounds = Rect{10.0f, 10.0f, 100.0f, 50.0f};
    Widget& lowerRef = root.addChild(std::move(lower));

    auto upper = std::make_unique<Widget>("Button", "upper");
    upper->layoutStyle().bounds = Rect{10.0f, 10.0f, 100.0f, 50.0f};
    upper->setZIndex(10);
    Widget& upperRef = root.addChild(std::move(upper));

    int lowerClicks = 0;
    int upperClicks = 0;
    lowerRef.setOnClick([&] { ++lowerClicks; });
    upperRef.setOnClick([&] { ++upperClicks; });

    InputState input;
    InputDispatcher dispatcher;
    moveToButton(input, dispatcher, root, 30.0, 30.0);
    EXPECT_FALSE(lowerRef.isHovered());
    EXPECT_TRUE(upperRef.isHovered());
    clickCurrentPosition(input, dispatcher, root);

    EXPECT_EQ(lowerClicks, 0);
    EXPECT_EQ(upperClicks, 1);
}

TEST(InputDispatcher, HiddenAncestorExcludesDescendantFromHitTesting) {
    Widget root{"Page", "root"};
    root.layoutStyle().bounds = Rect{0.0f, 0.0f, 200.0f, 100.0f};

    auto panel = std::make_unique<Widget>("Panel", "panel");
    panel->layoutStyle().bounds = Rect{0.0f, 0.0f, 150.0f, 80.0f};
    Widget& panelRef = root.addChild(std::move(panel));

    auto button = std::make_unique<Widget>("Button", "button");
    button->layoutStyle().bounds = Rect{10.0f, 10.0f, 80.0f, 40.0f};
    Widget& buttonRef = panelRef.addChild(std::move(button));
    panelRef.setVisible(false);

    InputState input;
    InputDispatcher dispatcher;
    moveToButton(input, dispatcher, root, 20.0, 20.0);

    EXPECT_FALSE(buttonRef.isHovered());
    EXPECT_TRUE(dispatcher.hoveredId().empty());
}

TEST(InputDispatcher, FocusLossClearsHoverAndPressedCapture) {
    Widget root{"Page", "root"};
    root.layoutStyle().bounds = Rect{0.0f, 0.0f, 200.0f, 100.0f};
    auto button = std::make_unique<Widget>("Button", "button");
    button->layoutStyle().bounds = Rect{10.0f, 10.0f, 80.0f, 40.0f};
    Widget& buttonRef = root.addChild(std::move(button));

    InputState input;
    InputDispatcher dispatcher;
    moveToButton(input, dispatcher, root, 20.0, 20.0);
    input.onMouseButton(MouseButton::Left, true);
    dispatcher.update(root, input);
    ASSERT_TRUE(buttonRef.isHovered());
    ASSERT_TRUE(buttonRef.isPressed());
    ASSERT_FALSE(dispatcher.capturedId().empty());

    input.onFocusLost();
    dispatcher.update(root, input);

    EXPECT_FALSE(buttonRef.isHovered());
    EXPECT_FALSE(buttonRef.isPressed());
    EXPECT_TRUE(dispatcher.hoveredId().empty());
    EXPECT_TRUE(dispatcher.capturedId().empty());
}

} // namespace
} // namespace tuneui
