#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <tuneui/document/Document.h>
#include <tuneui/widgets/WidgetRegistry.h>

namespace tuneui {

struct RuntimeTree {
    std::unique_ptr<Widget> root;
    std::unordered_map<NodeId, Widget*> nodes;
    std::unordered_map<std::string, Widget*> layers;

    const std::vector<std::string>& errors() const { return errors_; }
    bool valid() const { return root != nullptr && errors_.empty(); }

private:
    friend class WidgetFactory;
    std::vector<std::string> errors_;
};

/** Converts document nodes into retained runtime widgets using a registry. */
class WidgetFactory {
public:
    explicit WidgetFactory(const WidgetRegistry& registry) : registry_(registry) {}

    /** Builds all layers and nodes for one loaded document page. */
    RuntimeTree create(const UIDocument& document, const std::string& pageId) const;
    /** Builds one node and its descendants; used for incremental insertion. */
    RuntimeTree createSubtree(const NodeData& node) const;
    /** Creates only the widget for one node, without its descendants. */
    std::unique_ptr<Widget> createNodeShell(const NodeData& node, std::vector<std::string>& errors) const;
    /** Applies the node's complete serializable state while preserving its instance. */
    bool updateNode(const NodeData& node, Widget& widget, std::vector<std::string>& errors) const;
    /** Creates a layer widget and all of its document children. */
    RuntimeTree createLayerSubtree(const LayerData& layer, const Rect& pageBounds) const;
    /** Synchronizes a layer's document-controlled properties. */
    bool updateLayer(const LayerData& layer, Widget& widget, const Rect& pageBounds,
                     std::vector<std::string>& errors) const;

private:
    const WidgetRegistry& registry_;
    std::unique_ptr<Widget> createNode(const NodeData& node, RuntimeTree& result) const;
};

} // namespace tuneui
