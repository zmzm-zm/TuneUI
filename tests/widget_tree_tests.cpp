#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include <tuneui/ui/Widget.h>

namespace tuneui {
namespace {

TEST(WidgetTree, BuildsStableEscapedPathIds) {
    Widget root{"Page", "root/node"};
    auto child = std::make_unique<Widget>("Panel", "child%key");
    auto grandchild = std::make_unique<Widget>("Button", "confirm");
    Widget& childRef = root.addChild(std::move(child));
    Widget& grandchildRef = childRef.addChild(std::move(grandchild));

    EXPECT_EQ(root.id(), "root%2Fnode");
    EXPECT_EQ(childRef.id(), "root%2Fnode/child%25key");
    EXPECT_EQ(grandchildRef.id(), "root%2Fnode/child%25key/confirm");
    EXPECT_EQ(root.findChild("child%key"), &childRef);
    EXPECT_EQ(root.findById(grandchildRef.id()), &grandchildRef);
    EXPECT_EQ(root.findById("missing"), nullptr);
}

TEST(WidgetTree, DetachingChildResetsParentAndRebuildsItsSubtreeIds) {
    Widget root{"Page", "root"};
    auto child = std::make_unique<Widget>("Panel", "panel");
    auto nested = std::make_unique<Widget>("Button", "ok");
    Widget& childRef = root.addChild(std::move(child));
    Widget& nestedRef = childRef.addChild(std::move(nested));
    ASSERT_EQ(nestedRef.id(), "root/panel/ok");

    std::unique_ptr<Widget> detached = root.removeChild("panel");

    ASSERT_NE(detached, nullptr);
    EXPECT_EQ(detached->parent(), nullptr);
    EXPECT_EQ(detached->id(), "panel");
    ASSERT_EQ(detached->findById("panel/ok"), &nestedRef);
    EXPECT_EQ(nestedRef.parent(), detached.get());
    EXPECT_EQ(root.findChild("panel"), nullptr);
    EXPECT_EQ(root.removeChild("missing"), nullptr);
}

TEST(WidgetTree, RejectsNullAndDuplicateSiblingChildren) {
    Widget root{"Page", "root"};
    EXPECT_THROW(root.addChild(nullptr), std::invalid_argument);

    auto child = std::make_unique<Widget>("Panel", "same");
    root.addChild(std::move(child));
    EXPECT_THROW(root.addChild(std::make_unique<Widget>("Button", "same")), std::invalid_argument);
}

TEST(WidgetTree, ReplacingPropertyPreservesItsPositionAndUpdatesMetadata) {
    Widget widget{"Label", "label"};
    widget.setProperty("text", std::string{"first"}, true, false);
    widget.setProperty("fontSize", 16.0, true, true);
    widget.setProperty("text", std::string{"second"}, false, true);

    ASSERT_EQ(widget.properties().size(), 2u);
    EXPECT_EQ(widget.properties()[0].name, "text");
    EXPECT_EQ(std::get<std::string>(widget.properties()[0].value), "second");
    EXPECT_FALSE(widget.properties()[0].serializable);
    EXPECT_TRUE(widget.properties()[0].affectsLayout);
    EXPECT_EQ(widget.properties()[1].name, "fontSize");
}

TEST(WidgetTree, DisabledWidgetDoesNotInvokeClickHandler) {
    Widget widget{"Button", "button"};
    int clicks = 0;
    widget.setOnClick([&clicks] { ++clicks; });

    widget.setEnabled(false);
    widget.invokeClick();
    EXPECT_EQ(clicks, 0);

    widget.setEnabled(true);
    widget.invokeClick();
    EXPECT_EQ(clicks, 1);
}

} // namespace
} // namespace tuneui
