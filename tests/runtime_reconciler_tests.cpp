#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

#include <tuneui/document/Document.h>
#include <tuneui/runtime/RuntimeReconciler.h>
#include <tuneui/ui/Layout.h>
#include <tuneui/ui/Widget.h>
#include <tuneui/widgets/WidgetFactory.h>
#include <tuneui/widgets/WidgetRegistry.h>

namespace tuneui {
namespace {

class TemporaryProject {
public:
    TemporaryProject() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        // Use the test working directory rather than the global TEMP folder.
        // Some Windows/CLion environments expose TEMP but deny directory creation
        // beneath it. CTest runs this fixture from the writable build/tests folder.
        root = std::filesystem::current_path() /
               ("tuneui_runtime_reconciler_" + std::to_string(stamp));

        std::error_code error;
        std::filesystem::create_directories(root / "pages", error);
        if (error) {
            throw std::filesystem::filesystem_error(
                "Unable to create RuntimeReconciler test project directory",
                root / "pages",
                error);
        }

        std::ofstream project(root / "project.json", std::ios::binary);
        if (!project) {
            throw std::runtime_error("Unable to create RuntimeReconciler test project manifest: " +
                                     (root / "project.json").string());
        }
        project << R"json({
  "format": "tuneui",
  "version": 1,
  "name": "Runtime Reconciler Tests",
  "designSize": [320, 200],
  "startupPage": "main",
  "pages": [
    { "id": "main", "source": "pages/main.json" }
  ]
})json";

        project.close();
        if (!project) {
            throw std::runtime_error("Unable to write RuntimeReconciler test project manifest: " +
                                     (root / "project.json").string());
        }

        std::ofstream page(root / "pages/main.json", std::ios::binary);
        if (!page) {
            throw std::runtime_error("Unable to create RuntimeReconciler test page: " +
                                     (root / "pages/main.json").string());
        }
        page << R"json({
  "id": "main",
  "background": [0, 0, 0, 0],
  "layers": [
    {
      "id": "base",
      "zIndex": 0,
      "clip": false,
      "children": [
        {
          "id": "button",
          "type": "Button",
          "layout": { "position": [10, 12], "size": [80, 30] },
          "properties": { "text": "before" },
          "children": []
        }
      ]
    }
  ]
})json";
        page.close();
        if (!page) {
            throw std::runtime_error("Unable to write RuntimeReconciler test page: " +
                                     (root / "pages/main.json").string());
        }
    }

    ~TemporaryProject() {
        std::error_code error;
        std::filesystem::remove_all(root, error);
    }

    std::filesystem::path root;
};

class RuntimeReconcilerTests : public ::testing::Test {
protected:
    void SetUp() override {
        registerBuiltinWidgets(registry_);
        ASSERT_TRUE(document_.load(project_.root / "project.json"))
            << (document_.errors().empty() ? "" : document_.errors().front().message);
        runtime_ = factory_.create(document_, "main");
        ASSERT_TRUE(runtime_.valid())
            << (runtime_.errors().empty() ? "" : runtime_.errors().front());
    }

    bool reconcile() {
        std::vector<std::string> errors;
        const bool success = reconciler_.reconcile(document_, "main", factory_, runtime_, errors);
        if (!success) {
            for (const std::string& error : errors) ADD_FAILURE() << error;
        }
        return success;
    }

    TemporaryProject project_;
    UIDocument document_;
    WidgetRegistry registry_;
    WidgetFactory factory_{registry_};
    RuntimeTree runtime_;
    RuntimeReconciler reconciler_;
};

TEST_F(RuntimeReconcilerTests, AppliesMultipleChangesAndPreservesWidgetInstance) {
    Widget* original = runtime_.nodes.at("button");
    ASSERT_NE(original, nullptr);

    bool clicked = false;
    original->setOnClick([&clicked] { clicked = true; });

    ASSERT_TRUE(document_.setProperty("button", "text", "after"));
    ASSERT_TRUE(document_.setLayout(
        "button",
        Json{{"position", Json::array({33, 27})}, {"size", Json::array({100, 42})}}));
    ASSERT_TRUE(document_.setProperty("button", "fontSize", 21.0));
    ASSERT_EQ(document_.pendingChangeSet().changes.size(), 3u);

    ASSERT_TRUE(reconcile());
    EXPECT_TRUE(document_.pendingChangeSet().empty());
    ASSERT_EQ(runtime_.nodes.at("button"), original);

    const Property* text = original->property("text");
    ASSERT_NE(text, nullptr);
    ASSERT_TRUE(std::holds_alternative<std::string>(text->value));
    EXPECT_EQ(std::get<std::string>(text->value), "after");

    LayoutEngine::calculate(*runtime_.root);
    EXPECT_TRUE(rectsEqual(original->bounds(), Rect{33.0f, 27.0f, 100.0f, 42.0f}));
    original->invokeClick();
    EXPECT_TRUE(clicked);
}

TEST_F(RuntimeReconcilerTests, InsertedSubtreeIsAttachedAndAllNodeIdsAreMapped) {
    NodeData group;
    group.id = "group";
    group.type = "Panel";
    group.layout = Json{{"position", Json::array({20, 30})}, {"size", Json::array({180, 100})}};

    NodeData label;
    label.id = "nested_label";
    label.type = "Label";
    label.properties = Json{{"text", "nested"}};
    group.children.push_back(std::move(label));

    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(group)));
    ASSERT_TRUE(reconcile());

    ASSERT_TRUE(runtime_.nodes.contains("group"));
    ASSERT_TRUE(runtime_.nodes.contains("nested_label"));
    Widget* groupWidget = runtime_.nodes.at("group");
    Widget* labelWidget = runtime_.nodes.at("nested_label");
    ASSERT_NE(groupWidget, nullptr);
    ASSERT_NE(labelWidget, nullptr);
    EXPECT_EQ(groupWidget->parent(), runtime_.root->findChild("base"));
    EXPECT_EQ(labelWidget->parent(), groupWidget);
    EXPECT_EQ(groupWidget->findChild("nested_label"), labelWidget);
}

TEST_F(RuntimeReconcilerTests, ParentThenChildInsertedInOneBatchKeepsDocumentOrder) {
    NodeData group;
    group.id = "group";
    group.type = "Panel";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(group)));

    NodeData child;
    child.id = "child";
    child.type = "Label";
    ASSERT_TRUE(document_.insertNode("main", "base", "group", std::move(child)));

    NodeData sibling;
    sibling.id = "sibling";
    sibling.type = "Panel";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(sibling)));
    ASSERT_EQ(document_.pendingChangeSet().changes.size(), 3u);

    ASSERT_TRUE(reconcile());
    ASSERT_TRUE(runtime_.nodes.contains("group"));
    ASSERT_TRUE(runtime_.nodes.contains("child"));
    ASSERT_TRUE(runtime_.nodes.contains("sibling"));
    EXPECT_EQ(runtime_.nodes.at("child")->parent(), runtime_.nodes.at("group"));

    const auto& layerChildren = runtime_.root->findChild("base")->children();
    ASSERT_EQ(layerChildren.size(), 3u);
    EXPECT_EQ(layerChildren[1]->key(), "group");
    EXPECT_EQ(layerChildren[2]->key(), "sibling");
}

TEST_F(RuntimeReconcilerTests, InsertsAChildUnderAnExistingRuntimeParent) {
    NodeData group;
    group.id = "group";
    group.type = "Panel";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(group)));
    ASSERT_TRUE(reconcile());

    NodeData label;
    label.id = "child_label";
    label.type = "Label";
    label.properties = Json{{"text", "child"}};
    ASSERT_TRUE(document_.insertNode("main", "base", "group", std::move(label)));
    ASSERT_TRUE(reconcile());

    ASSERT_TRUE(runtime_.nodes.contains("child_label"));
    EXPECT_EQ(runtime_.nodes.at("child_label")->parent(), runtime_.nodes.at("group"));
}

TEST_F(RuntimeReconcilerTests, RemovingANodeAlsoRemovesItsDescendantsFromRuntimeMap) {
    NodeData group;
    group.id = "group";
    group.type = "Panel";
    NodeData child;
    child.id = "child";
    child.type = "Label";
    group.children.push_back(std::move(child));

    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(group)));
    ASSERT_TRUE(reconcile());
    ASSERT_TRUE(runtime_.nodes.contains("group"));
    ASSERT_TRUE(runtime_.nodes.contains("child"));

    ASSERT_TRUE(document_.removeNode("group"));
    ASSERT_TRUE(reconcile());

    EXPECT_FALSE(runtime_.nodes.contains("group"));
    EXPECT_FALSE(runtime_.nodes.contains("child"));
    EXPECT_EQ(runtime_.root->findChild("base")->findChild("group"), nullptr);
}

TEST_F(RuntimeReconcilerTests, RemovingAPropertyRestoresItsDescriptorDefault) {
    ASSERT_TRUE(document_.removeProperty("button", "text"));
    ASSERT_TRUE(reconcile());

    const Property* text = runtime_.nodes.at("button")->property("text");
    ASSERT_NE(text, nullptr);
    ASSERT_TRUE(std::holds_alternative<std::string>(text->value));
    EXPECT_TRUE(std::get<std::string>(text->value).empty());
}

TEST_F(RuntimeReconcilerTests, RuntimeOnlyPropertiesSurviveDocumentSynchronization) {
    Widget* button = runtime_.nodes.at("button");
    button->setProperty("runtimeTag", std::string("preserve-me"), false);

    ASSERT_TRUE(document_.setProperty("button", "text", "changed"));
    ASSERT_TRUE(reconcile());

    const Property* runtimeTag = button->property("runtimeTag");
    ASSERT_NE(runtimeTag, nullptr);
    EXPECT_FALSE(runtimeTag->serializable);
    EXPECT_EQ(std::get<std::string>(runtimeTag->value), "preserve-me");
}

TEST_F(RuntimeReconcilerTests, InsertedThenRemovedNodeDoesNotReachTheRuntimeTree) {
    NodeData transient;
    transient.id = "transient";
    transient.type = "Panel";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(transient)));
    ASSERT_TRUE(document_.removeNode("transient"));

    ASSERT_TRUE(reconcile());
    EXPECT_FALSE(runtime_.nodes.contains("transient"));
    EXPECT_TRUE(document_.pendingChangeSet().empty());
}

TEST_F(RuntimeReconcilerTests, FailedInsertionKeepsThePendingChangeForCorrection) {
    NodeData invalid;
    invalid.id = "unknown_widget";
    invalid.type = "NotRegistered";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(invalid)));

    std::vector<std::string> errors;
    EXPECT_FALSE(reconciler_.reconcile(document_, "main", factory_, runtime_, errors));
    EXPECT_FALSE(errors.empty());
    EXPECT_TRUE(document_.pendingChangeSet().changes.size() == 1u);
    EXPECT_FALSE(runtime_.nodes.contains("unknown_widget"));
}


TEST_F(RuntimeReconcilerTests, MovingNodeBetweenParentsPreservesWidgetAndClickHandler) {
    NodeData group;
    group.id = "group";
    group.type = "Panel";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(group)));
    ASSERT_TRUE(reconcile());

    Widget* original = runtime_.nodes.at("button");
    bool clicked = false;
    original->setOnClick([&clicked] { clicked = true; });

    ASSERT_TRUE(document_.moveNode("button", "main", "base", "group", 0));
    ASSERT_TRUE(reconcile());

    EXPECT_EQ(runtime_.nodes.at("button"), original);
    EXPECT_EQ(original->parent(), runtime_.nodes.at("group"));
    original->invokeClick();
    EXPECT_TRUE(clicked);
}

TEST_F(RuntimeReconcilerTests, MovingNodeBetweenLayersPreservesWidgetIdentity) {
    LayerData overlay;
    overlay.id = "overlay";
    overlay.zIndex = 3;
    ASSERT_TRUE(document_.insertLayer("main", std::move(overlay)));
    ASSERT_TRUE(reconcile());

    Widget* original = runtime_.nodes.at("button");
    ASSERT_TRUE(document_.moveNode("button", "main", "overlay"));
    ASSERT_TRUE(reconcile());

    EXPECT_EQ(runtime_.nodes.at("button"), original);
    EXPECT_EQ(original->parent(), runtime_.layers.at("overlay"));
    EXPECT_FALSE(runtime_.layers.at("base")->findChild("button"));
}

TEST_F(RuntimeReconcilerTests, ChangingNodeTypeReplacesWidgetButPreservesChildrenAndRuntimeState) {
    NodeData nested;
    nested.id = "nested";
    nested.type = "Label";
    nested.properties = Json{{"text", "child"}};
    ASSERT_TRUE(document_.insertNode("main", "base", "button", std::move(nested)));
    ASSERT_TRUE(reconcile());

    Widget* oldButton = runtime_.nodes.at("button");
    Widget* nestedWidget = runtime_.nodes.at("nested");
    bool clicked = false;
    oldButton->setOnClick([&clicked] { clicked = true; });
    oldButton->setProperty("runtimeToken", std::string("kept"), false);

    ASSERT_TRUE(document_.setNodeType("button", "Label"));
    ASSERT_TRUE(reconcile());

    Widget* replacement = runtime_.nodes.at("button");
    ASSERT_NE(replacement, oldButton);
    EXPECT_EQ(replacement->type(), "Label");
    EXPECT_EQ(replacement->findChild("nested"), nestedWidget);
    EXPECT_EQ(nestedWidget->parent(), replacement);
    const Property* runtimeToken = replacement->property("runtimeToken");
    ASSERT_NE(runtimeToken, nullptr);
    EXPECT_FALSE(runtimeToken->serializable);
    EXPECT_EQ(std::get<std::string>(runtimeToken->value), "kept");
    replacement->invokeClick();
    EXPECT_TRUE(clicked);
}

TEST_F(RuntimeReconcilerTests, RejectsMovingNodeIntoItsOwnDescendant) {
    NodeData group;
    group.id = "group";
    group.type = "Panel";
    NodeData child;
    child.id = "child";
    child.type = "Label";
    group.children.push_back(std::move(child));
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(group)));
    ASSERT_TRUE(reconcile());

    const std::uint64_t revision = document_.revision();
    EXPECT_FALSE(document_.moveNode("group", "main", "base", "child"));
    EXPECT_EQ(document_.revision(), revision);
}

TEST_F(RuntimeReconcilerTests, InsertsUpdatesReordersAndRemovesLayers) {
    LayerData overlay;
    overlay.id = "overlay";
    overlay.zIndex = 2;
    NodeData label;
    label.id = "overlay_label";
    label.type = "Label";
    label.properties = Json{{"text", "layer"}};
    overlay.children.push_back(std::move(label));

    ASSERT_TRUE(document_.insertLayer("main", std::move(overlay)));
    ASSERT_TRUE(reconcile());
    ASSERT_TRUE(runtime_.layers.contains("overlay"));
    ASSERT_TRUE(runtime_.nodes.contains("overlay_label"));

    ASSERT_TRUE(document_.setLayerZIndex("main", "overlay", 8));
    ASSERT_TRUE(document_.setLayerClip("main", "overlay", true));
    ASSERT_TRUE(document_.setLayerLayout(
        "main", "overlay",
        Json{{"position", Json::array({5, 6})}, {"size", Json::array({250, 150})}}));
    ASSERT_TRUE(document_.moveLayer("main", "overlay", 0));
    ASSERT_TRUE(reconcile());

    Widget* overlayWidget = runtime_.layers.at("overlay");
    EXPECT_EQ(runtime_.root->children().front().get(), overlayWidget);
    EXPECT_EQ(overlayWidget->zIndex(), 8);
    ASSERT_NE(overlayWidget->property("clip"), nullptr);
    EXPECT_TRUE(std::get<bool>(overlayWidget->property("clip")->value));
    LayoutEngine::calculate(*runtime_.root);
    EXPECT_TRUE(rectsEqual(overlayWidget->bounds(), Rect{5.0f, 6.0f, 250.0f, 150.0f}));

    ASSERT_TRUE(document_.removeLayer("main", "overlay"));
    ASSERT_TRUE(reconcile());
    EXPECT_FALSE(runtime_.layers.contains("overlay"));
    EXPECT_FALSE(runtime_.nodes.contains("overlay_label"));
}

TEST_F(RuntimeReconcilerTests, MovingNodeOutOfLayerBeforeRemovingLayerKeepsMovedNode) {
    LayerData overlay;
    overlay.id = "overlay";
    ASSERT_TRUE(document_.insertLayer("main", std::move(overlay)));
    ASSERT_TRUE(reconcile());

    Widget* original = runtime_.nodes.at("button");
    ASSERT_TRUE(document_.moveNode("button", "main", "overlay"));
    ASSERT_TRUE(document_.removeLayer("main", "base"));
    ASSERT_TRUE(reconcile());

    EXPECT_EQ(runtime_.nodes.at("button"), original);
    EXPECT_EQ(original->parent(), runtime_.layers.at("overlay"));
    EXPECT_FALSE(runtime_.layers.contains("base"));
}


TEST_F(RuntimeReconcilerTests, KeepsEarlierSuccessfulInsertionsMappedWhenLaterInsertionFails) {
    NodeData valid;
    valid.id = "valid_first";
    valid.type = "Panel";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(valid)));

    NodeData invalid;
    invalid.id = "invalid_second";
    invalid.type = "NotRegistered";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(invalid)));

    std::vector<std::string> errors;
    EXPECT_FALSE(reconciler_.reconcile(document_, "main", factory_, runtime_, errors));
    ASSERT_FALSE(errors.empty());
    ASSERT_TRUE(runtime_.nodes.contains("valid_first"));
    EXPECT_EQ(runtime_.root->findChild("base")->findChild("valid_first"),
              runtime_.nodes.at("valid_first"));

    ASSERT_TRUE(document_.setNodeType("invalid_second", "Panel"));
    ASSERT_TRUE(reconcile());
    ASSERT_TRUE(runtime_.nodes.contains("invalid_second"));
    const auto* layer = runtime_.root->findChild("base");
    ASSERT_NE(layer, nullptr);
    EXPECT_EQ(layer->children().size(), 3u);
    EXPECT_EQ(layer->children()[1]->key(), "valid_first");
    EXPECT_EQ(layer->children()[2]->key(), "invalid_second");
}

TEST_F(RuntimeReconcilerTests, ReordersSiblingsWithoutReplacingTheirWidgets) {
    NodeData first;
    first.id = "first";
    first.type = "Panel";
    NodeData second;
    second.id = "second";
    second.type = "Panel";
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(first)));
    ASSERT_TRUE(document_.insertNode("main", "base", {}, std::move(second)));
    ASSERT_TRUE(reconcile());

    Widget* firstWidget = runtime_.nodes.at("first");
    Widget* secondWidget = runtime_.nodes.at("second");
    ASSERT_TRUE(document_.moveNode("first", "main", "base", {}, 2));
    ASSERT_TRUE(reconcile());

    const auto* layer = runtime_.root->findChild("base");
    ASSERT_NE(layer, nullptr);
    ASSERT_EQ(layer->children().size(), 3u);
    EXPECT_EQ(layer->children()[1].get(), secondWidget);
    EXPECT_EQ(layer->children()[2].get(), firstWidget);
    EXPECT_EQ(runtime_.nodes.at("first"), firstWidget);
    EXPECT_EQ(runtime_.nodes.at("second"), secondWidget);
}


TEST_F(RuntimeReconcilerTests, KeepsInsertedLayerAndEarlierChildrenMappedWhenLaterChildFails) {
    LayerData overlay;
    overlay.id = "overlay";

    NodeData valid;
    valid.id = "layer_valid_child";
    valid.type = "Panel";
    overlay.children.push_back(std::move(valid));

    NodeData invalid;
    invalid.id = "layer_invalid_child";
    invalid.type = "NotRegistered";
    overlay.children.push_back(std::move(invalid));

    ASSERT_TRUE(document_.insertLayer("main", std::move(overlay)));
    std::vector<std::string> errors;
    EXPECT_FALSE(reconciler_.reconcile(document_, "main", factory_, runtime_, errors));
    ASSERT_FALSE(errors.empty());
    ASSERT_TRUE(runtime_.layers.contains("overlay"));
    ASSERT_TRUE(runtime_.nodes.contains("layer_valid_child"));

    ASSERT_TRUE(document_.setNodeType("layer_invalid_child", "Label"));
    ASSERT_TRUE(reconcile());
    ASSERT_TRUE(runtime_.nodes.contains("layer_invalid_child"));
    const Widget* layer = runtime_.layers.at("overlay");
    ASSERT_NE(layer, nullptr);
    ASSERT_EQ(layer->children().size(), 2u);
    EXPECT_EQ(layer->children()[0]->key(), "layer_valid_child");
    EXPECT_EQ(layer->children()[1]->key(), "layer_invalid_child");
}


} // namespace
} // namespace tuneui
