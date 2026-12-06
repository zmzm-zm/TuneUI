#include <gtest/gtest.h>

#include <memory>

#include <tuneui/ui/Layout.h>
#include <tuneui/ui/Widget.h>

namespace tuneui {
namespace {

TEST(LayoutEngine, AbsoluteLayoutAppliesParentContentBoxAndChildMargins) {
    Widget root{"Page", "root"};
    root.layoutStyle().bounds = Rect{0.0f, 0.0f, 300.0f, 200.0f};
    root.layoutStyle().box.borderLeft = 2.0f;
    root.layoutStyle().box.paddingLeft = 5.0f;
    root.layoutStyle().box.borderTop = 3.0f;
    root.layoutStyle().box.paddingTop = 4.0f;

    auto child = std::make_unique<Widget>("Panel", "child");
    child->layoutStyle().bounds = Rect{10.0f, 12.0f, 100.0f, 40.0f};
    child->layoutStyle().box.marginLeft = 1.0f;
    child->layoutStyle().box.marginTop = 2.0f;
    child->layoutStyle().box.marginRight = 3.0f;
    child->layoutStyle().box.marginBottom = 4.0f;
    Widget& childRef = root.addChild(std::move(child));

    LayoutEngine::calculate(root);

    EXPECT_TRUE(rectsEqual(childRef.bounds(), Rect{18.0f, 21.0f, 96.0f, 34.0f}));
    EXPECT_FALSE(root.isLayoutDirty());
    EXPECT_FALSE(childRef.isLayoutDirty());
}

TEST(LayoutEngine, HorizontalLayoutPositionsChildrenAndAppliesSpacing) {
    Widget root{"Panel", "root"};
    root.layoutStyle().bounds = Rect{0.0f, 0.0f, 300.0f, 100.0f};
    root.layoutStyle().mode = LayoutMode::Horizontal;
    root.layoutStyle().spacing = 8.0f;
    root.layoutStyle().box.borderLeft = 2.0f;
    root.layoutStyle().box.paddingLeft = 10.0f;
    root.layoutStyle().box.paddingTop = 5.0f;

    auto first = std::make_unique<Widget>("Panel", "first");
    first->layoutStyle().bounds = Rect{0.0f, 0.0f, 40.0f, 20.0f};
    first->layoutStyle().box.marginLeft = 2.0f;
    first->layoutStyle().box.marginRight = 3.0f;
    first->layoutStyle().box.marginTop = 4.0f;
    first->layoutStyle().box.marginBottom = 1.0f;
    Widget& firstRef = root.addChild(std::move(first));

    auto second = std::make_unique<Widget>("Panel", "second");
    second->layoutStyle().bounds = Rect{0.0f, 0.0f, 30.0f, 15.0f};
    second->layoutStyle().box.marginLeft = 1.0f;
    second->layoutStyle().box.marginTop = 2.0f;
    Widget& secondRef = root.addChild(std::move(second));

    LayoutEngine::calculate(root);

    EXPECT_TRUE(rectsEqual(firstRef.bounds(), Rect{14.0f, 9.0f, 35.0f, 90.0f}));
    EXPECT_TRUE(rectsEqual(secondRef.bounds(), Rect{66.0f, 7.0f, 29.0f, 93.0f}));
}

TEST(LayoutEngine, VerticalLayoutPositionsChildrenAndAppliesSpacing) {
    Widget root{"Panel", "root"};
    root.layoutStyle().bounds = Rect{0.0f, 0.0f, 200.0f, 160.0f};
    root.layoutStyle().mode = LayoutMode::Vertical;
    root.layoutStyle().spacing = 6.0f;
    root.layoutStyle().box.paddingLeft = 10.0f;
    root.layoutStyle().box.paddingTop = 8.0f;

    auto first = std::make_unique<Widget>("Panel", "first");
    first->layoutStyle().bounds = Rect{0.0f, 0.0f, 30.0f, 20.0f};
    first->layoutStyle().box.marginTop = 2.0f;
    first->layoutStyle().box.marginBottom = 3.0f;
    Widget& firstRef = root.addChild(std::move(first));

    auto second = std::make_unique<Widget>("Panel", "second");
    second->layoutStyle().bounds = Rect{0.0f, 0.0f, 40.0f, 15.0f};
    second->layoutStyle().box.marginLeft = 4.0f;
    second->layoutStyle().box.marginTop = 1.0f;
    second->layoutStyle().box.marginBottom = 2.0f;
    Widget& secondRef = root.addChild(std::move(second));

    LayoutEngine::calculate(root);

    EXPECT_TRUE(rectsEqual(firstRef.bounds(), Rect{10.0f, 10.0f, 190.0f, 15.0f}));
    EXPECT_TRUE(rectsEqual(secondRef.bounds(), Rect{14.0f, 40.0f, 186.0f, 12.0f}));
}

TEST(LayoutEngine, ParentInvalidationRecalculatesDescendantBounds) {
    Widget root{"Panel", "root"};
    root.layoutStyle().bounds = Rect{0.0f, 0.0f, 200.0f, 100.0f};
    auto child = std::make_unique<Widget>("Panel", "child");
    child->layoutStyle().bounds = Rect{10.0f, 10.0f, 50.0f, 20.0f};
    Widget& childRef = root.addChild(std::move(child));

    LayoutEngine::calculate(root);
    EXPECT_TRUE(rectsEqual(childRef.bounds(), Rect{10.0f, 10.0f, 50.0f, 20.0f}));

    root.layoutStyle().box.paddingLeft = 12.0f;
    EXPECT_TRUE(root.isLayoutDirty());
    EXPECT_TRUE(childRef.isLayoutDirty());
    LayoutEngine::calculate(root);

    EXPECT_TRUE(rectsEqual(childRef.bounds(), Rect{22.0f, 10.0f, 50.0f, 20.0f}));
    EXPECT_FALSE(root.isLayoutDirty());
    EXPECT_FALSE(childRef.isLayoutDirty());
}

} // namespace
} // namespace tuneui
