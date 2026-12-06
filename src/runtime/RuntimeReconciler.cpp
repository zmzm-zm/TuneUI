#include <tuneui/runtime/RuntimeReconciler.h>

#include <algorithm>
#include <exception>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <tuneui/ui/Widget.h>

namespace tuneui {
namespace {

using ChildOrder = std::unordered_map<Widget*, std::vector<std::string>>;

void appendError(std::vector<std::string>& errors, std::string message) {
    errors.push_back(std::move(message));
}

bool normalizeChildren(Widget& parent, const std::vector<std::string>& desiredKeys,
                       std::vector<std::string>& errors) {
    for (std::size_t index = 0; index < desiredKeys.size(); ++index) {
        const std::string& key = desiredKeys[index];
        Widget* child = parent.findChild(key);
        if (!child) {
            appendError(errors, "Runtime child '" + key + "' is missing while normalizing order");
            return false;
        }

        const std::size_t currentIndex = parent.childIndex(key);
        if (currentIndex == index) continue;

        std::unique_ptr<Widget> detached = parent.removeChild(key);
        if (!detached) {
            appendError(errors, "Failed to detach runtime child '" + key + "' while reordering");
            return false;
        }
        try {
            parent.insertChild(std::move(detached), index);
        } catch (const std::exception& exception) {
            appendError(errors, "Failed to reorder runtime child '" + key + "': " + exception.what());
            return false;
        }
    }

    // Any children left after the desired prefix are no longer in the document.
    while (parent.children().size() > desiredKeys.size()) {
        const std::string staleKey = parent.children().back()->key();
        if (!parent.removeChild(staleKey)) {
            appendError(errors, "Failed to remove stale runtime child '" + staleKey + "'");
            return false;
        }
    }
    return true;
}

} // namespace

bool RuntimeReconciler::reconcile(
    UIDocument& document,
    const std::string& pageId,
    const WidgetFactory& factory,
    RuntimeTree& runtime,
    std::vector<std::string>& errors) const {
    errors.clear();
    if (!document.isLoaded()) {
        errors.push_back("Cannot reconcile an unloaded UIDocument");
        return false;
    }
    if (!runtime.root) {
        errors.push_back("Cannot reconcile an empty runtime tree");
        return false;
    }

    const PageData* page = document.findPage(pageId);
    if (!page) {
        errors.push_back("Cannot reconcile missing page '" + pageId + "'");
        return false;
    }

    const ChangeSet changes = document.pendingChangeSet();
    if (changes.empty()) return true;

    std::unordered_set<NodeId> updatedNodes;
    std::unordered_set<std::string> updatedLayers;
    for (const ChangeSet::Change& change : changes.changes) {
        switch (change.kind) {
        case ChangeSet::Kind::PropertyChanged:
        case ChangeSet::Kind::PropertyRemoved:
        case ChangeSet::Kind::LayoutChanged:
            updatedNodes.insert(change.nodeId);
            break;
        case ChangeSet::Kind::LayerChanged:
            updatedLayers.insert(change.nodeId);
            break;
        case ChangeSet::Kind::NodeInserted:
        case ChangeSet::Kind::NodeRemoved:
        case ChangeSet::Kind::NodeMoved:
        case ChangeSet::Kind::NodeTypeChanged:
        case ChangeSet::Kind::LayerInserted:
        case ChangeSet::Kind::LayerRemoved:
        case ChangeSet::Kind::LayerMoved:
            break;
        }
    }

    std::unordered_map<NodeId, Widget*> desiredNodes;
    std::unordered_map<std::string, Widget*> desiredLayers;
    ChildOrder expectedChildren;
    const Rect pageBounds = runtime.root->layoutStyle().bounds;

    std::function<bool(const NodeData&, Widget&)> ensureNode;
    ensureNode = [&](const NodeData& node, Widget& parent) -> bool {
        Widget* widget = nullptr;
        auto existing = runtime.nodes.find(node.id);

        if (existing == runtime.nodes.end() || existing->second == nullptr) {
            std::unique_ptr<Widget> created = factory.createNodeShell(node, errors);
            if (!created) return false;
            widget = created.get();
            try {
                parent.addChild(std::move(created));
            } catch (const std::exception& exception) {
                appendError(errors, "Failed to attach node '" + node.id + "': " + exception.what());
                return false;
            }
            // Publish the mapping immediately. Reconciliation is deliberately
            // retryable rather than transactional: if a later sibling fails,
            // the next attempt must recognize this already-attached widget.
            runtime.nodes[node.id] = widget;
        } else {
            widget = existing->second;
            if (widget->type() != node.type) {
                std::unique_ptr<Widget> replacement = factory.createNodeShell(node, errors);
                if (!replacement) return false;

                // Preserve callbacks, non-serialized values, and visibility. The
                // factory is run again afterwards so document-controlled values
                // (for example Button.enabled) win over copied old state.
                widget->copyRuntimeStateTo(*replacement);
                if (!factory.updateNode(node, *replacement, errors)) return false;

                while (!widget->children().empty()) {
                    const std::string childKey = widget->children().front()->key();
                    std::unique_ptr<Widget> child = widget->removeChild(childKey);
                    if (!child) {
                        appendError(errors, "Failed to preserve child '" + childKey +
                                            "' while changing node type '" + node.id + "'");
                        return false;
                    }
                    try {
                        replacement->addChild(std::move(child));
                    } catch (const std::exception& exception) {
                        appendError(errors, "Failed to reattach child '" + childKey +
                                            "' after changing node type: " + exception.what());
                        return false;
                    }
                }

                Widget* oldParent = widget->parent();
                if (oldParent) {
                    const std::size_t oldIndex = oldParent->childIndex(widget->key());
                    std::unique_ptr<Widget> oldWidget = oldParent->removeChild(widget->key());
                    if (!oldWidget) {
                        appendError(errors, "Failed to detach old widget for type-changed node '" + node.id + "'");
                        return false;
                    }
                    if (oldParent == &parent) {
                        try {
                            widget = &parent.insertChild(std::move(replacement), oldIndex);
                        } catch (const std::exception& exception) {
                            appendError(errors, "Failed to insert replacement widget for node '" + node.id +
                                                "': " + exception.what());
                            return false;
                        }
                    } else {
                        try {
                            widget = &parent.addChild(std::move(replacement));
                        } catch (const std::exception& exception) {
                            appendError(errors, "Failed to move replacement widget for node '" + node.id +
                                                "': " + exception.what());
                            return false;
                        }
                    }
                } else {
                    appendError(errors, "Runtime node '" + node.id + "' has no parent for type replacement");
                    return false;
                }
                runtime.nodes[node.id] = widget;
            } else {
                if (widget->parent() != &parent) {
                    Widget* oldParent = widget->parent();
                    if (!oldParent) {
                        appendError(errors, "Runtime node '" + node.id + "' has no parent for reparenting");
                        return false;
                    }
                    std::unique_ptr<Widget> detached = oldParent->removeChild(widget->key());
                    if (!detached) {
                        appendError(errors, "Failed to detach moved runtime node '" + node.id + "'");
                        return false;
                    }
                    try {
                        parent.addChild(std::move(detached));
                    } catch (const std::exception& exception) {
                        appendError(errors, "Failed to reparent runtime node '" + node.id +
                                            "': " + exception.what());
                        return false;
                    }
                }
                if (updatedNodes.contains(node.id) && !factory.updateNode(node, *widget, errors)) {
                    return false;
                }
            }
        }

        desiredNodes[node.id] = widget;
        auto& expected = expectedChildren[widget];
        expected.reserve(node.children.size());
        for (const NodeData& child : node.children) {
            expected.push_back(child.id);
            if (!ensureNode(child, *widget)) return false;
        }
        return true;
    };

    std::vector<std::string>& expectedRootChildren = expectedChildren[runtime.root.get()];
    expectedRootChildren.reserve(page->layers.size());

    for (const LayerData& layer : page->layers) {
        Widget* layerWidget = nullptr;
        auto existingLayer = runtime.layers.find(layer.id);
        if (existingLayer == runtime.layers.end() || existingLayer->second == nullptr) {
            auto created = std::make_unique<Widget>("Layer", layer.id);
            if (!factory.updateLayer(layer, *created, pageBounds, errors)) return false;
            layerWidget = created.get();
            try {
                runtime.root->addChild(std::move(created));
            } catch (const std::exception& exception) {
                appendError(errors, "Failed to attach layer '" + layer.id + "': " + exception.what());
                return false;
            }
            // As with nodes, keep partial progress discoverable for retry.
            runtime.layers[layer.id] = layerWidget;
        } else {
            layerWidget = existingLayer->second;
            if (updatedLayers.contains(layer.id) || layerWidget->type() != "Layer") {
                if (!factory.updateLayer(layer, *layerWidget, pageBounds, errors)) return false;
            }
            if (layerWidget->parent() != runtime.root.get()) {
                Widget* oldParent = layerWidget->parent();
                if (!oldParent) {
                    appendError(errors, "Runtime layer '" + layer.id + "' has no parent");
                    return false;
                }
                std::unique_ptr<Widget> detached = oldParent->removeChild(layerWidget->key());
                if (!detached) {
                    appendError(errors, "Failed to detach moved layer '" + layer.id + "'");
                    return false;
                }
                try {
                    runtime.root->addChild(std::move(detached));
                } catch (const std::exception& exception) {
                    appendError(errors, "Failed to reattach layer '" + layer.id + "': " + exception.what());
                    return false;
                }
            }
        }

        desiredLayers[layer.id] = layerWidget;
        expectedRootChildren.push_back(layer.id);
        auto& expectedLayerChildren = expectedChildren[layerWidget];
        expectedLayerChildren.reserve(layer.children.size());
        for (const NodeData& node : layer.children) {
            expectedLayerChildren.push_back(node.id);
            if (!ensureNode(node, *layerWidget)) return false;
        }
    }

    // Normalize every retained parent only after all desired nodes have been
    // visited. This lets a child move out of a soon-to-be-removed ancestor or
    // layer before stale subtrees are destroyed.
    for (const auto& [parent, children] : expectedChildren) {
        if (!parent) continue;
        if (!normalizeChildren(*parent, children, errors)) return false;
    }

    runtime.nodes = std::move(desiredNodes);
    runtime.layers = std::move(desiredLayers);
    if (!document.clearChangeSet(changes.revision)) {
        // The snapshot was applied, but a newer change batch arrived. Keep it
        // queued so the next frame can synchronize it as well.
        return true;
    }
    return true;
}

} // namespace tuneui
