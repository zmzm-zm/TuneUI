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
    const std::vector<std::string>& errors() const { return errors_; }
    bool valid() const { return root != nullptr && errors_.empty(); }
private:
    friend class WidgetFactory;
    std::vector<std::string> errors_;
};

/** Converts an immutable document page into a separate retained runtime tree. */
class WidgetFactory {
public:
    explicit WidgetFactory(const WidgetRegistry& registry) : registry_(registry) {}
    RuntimeTree create(const UIDocument& document, const std::string& pageId) const;

private:
    const WidgetRegistry& registry_;
    std::unique_ptr<Widget> createNode(const NodeData& node, RuntimeTree& result) const;
};

} // namespace tuneui
