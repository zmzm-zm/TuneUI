#include <tuneui/widgets/WidgetFactory.h>

#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace tuneui {
namespace {

bool readNumber(const Json& value, float& out) {
    if (!value.is_number()) return false;
    const double number = value.get<double>();
    if (!std::isfinite(number)) return false;
    out = static_cast<float>(number);
    return std::isfinite(out);
}

bool convertValue(const Json& value, DescriptorValueType type, PropertyValue& out) {
    switch (type) {
    case DescriptorValueType::Boolean:
        if (!value.is_boolean()) return false;
        out = value.get<bool>();
        return true;
    case DescriptorValueType::Integer:
        if (!value.is_number_integer()) return false;
        out = value.get<std::int64_t>();
        return true;
    case DescriptorValueType::Number: {
        if (!value.is_number()) return false;
        const double number = value.get<double>();
        if (!std::isfinite(number)) return false;
        out = number;
        return true;
    }
    case DescriptorValueType::String:
        if (!value.is_string()) return false;
        out = value.get<std::string>();
        return true;
    case DescriptorValueType::Vec2:
    case DescriptorValueType::Color: {
        const std::size_t expected = type == DescriptorValueType::Vec2 ? 2 : 4;
        if (!value.is_array() || value.size() != expected) return false;
        std::array<float, 4> values{};
        for (std::size_t i = 0; i < expected; ++i) {
            if (!readNumber(value[i], values[i])) return false;
        }
        if (type == DescriptorValueType::Vec2) {
            out = Vec2(values[0], values[1]);
        } else {
            out = Color(values[0], values[1], values[2], values[3]);
        }
        return true;
    }
    case DescriptorValueType::Rect: {
        if (!value.is_array() || value.size() != 4) return false;
        std::array<float, 4> values{};
        for (std::size_t i = 0; i < values.size(); ++i) {
            if (!readNumber(value[i], values[i])) return false;
        }
        out = Rect{values[0], values[1], values[2], values[3]};
        return true;
    }
    }
    return false;
}

bool parseLayout(const Json& layout, LayoutStyle& style, std::string& error, const NodeId& id) {
    if (!layout.is_object()) {
        error = "Node '" + id + "': layout must be an object";
        return false;
    }

    if (layout.contains("mode")) {
        const Json& mode = layout["mode"];
        if (!mode.is_string()) {
            error = "Node '" + id + "': layout.mode must be a string";
            return false;
        }
        const std::string modeName = mode.get<std::string>();
        if (modeName == "absolute") style.mode = LayoutMode::Absolute;
        else if (modeName == "horizontal") style.mode = LayoutMode::Horizontal;
        else if (modeName == "vertical") style.mode = LayoutMode::Vertical;
        else {
            error = "Node '" + id + "': unsupported layout mode '" + modeName + "'";
            return false;
        }
    }

    if (layout.contains("position") || layout.contains("size")) {
        const Json position = layout.value("position", Json::array({0, 0}));
        const Json size = layout.value("size", Json::array({0, 0}));
        if (!position.is_array() || position.size() != 2 ||
            !size.is_array() || size.size() != 2) {
            error = "Node '" + id + "': position and size must be [x,y] arrays";
            return false;
        }

        float x = 0.0f;
        float y = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
        if (!readNumber(position[0], x) || !readNumber(position[1], y) ||
            !readNumber(size[0], width) || !readNumber(size[1], height)) {
            error = "Node '" + id + "': position and size must contain finite numbers";
            return false;
        }
        style.bounds = Rect{x, y, width, height};
    }

    if (layout.contains("spacing")) {
        float spacing = 0.0f;
        if (!readNumber(layout["spacing"], spacing)) {
            error = "Node '" + id + "': spacing must be a finite number";
            return false;
        }
        style.spacing = spacing;
    }

    return true;
}

} // namespace

bool WidgetFactory::updateNode(
    const NodeData& node,
    Widget& widget,
    std::vector<std::string>& errors) const {
    if (widget.type() != node.type) {
        errors.push_back(
            "Node '" + node.id + "': runtime type '" + widget.type() +
            "' does not match document type '" + node.type + "'");
        return false;
    }

    const WidgetDescriptor* descriptor = registry_.find(node.type);
    if (!descriptor) {
        errors.push_back("Node '" + node.id + "': unknown widget type '" + node.type + "'");
        return false;
    }

    LayoutStyle parsedLayout{};
    std::string layoutError;
    if (!parseLayout(node.layout, parsedLayout, layoutError, node.id)) {
        errors.push_back(std::move(layoutError));
        return false;
    }

    const std::size_t initialErrorCount = errors.size();
    std::vector<std::pair<const PropertyDescriptor*, PropertyValue>> convertedProperties;
    convertedProperties.reserve(node.properties.size());
    for (const auto& [name, jsonValue] : node.properties.items()) {
        const PropertyDescriptor* property = descriptor->findProperty(name);
        if (!property) {
            errors.push_back(
                "Node '" + node.id + "': unknown property '" + name + "' for " + node.type);
            continue;
        }

        PropertyValue converted;
        if (!convertValue(jsonValue, property->type, converted)) {
            errors.push_back(
                "Node '" + node.id + "': invalid value type for property '" + name + "'");
            continue;
        }
        convertedProperties.emplace_back(property, std::move(converted));
    }

    // Report every invalid serialized property in one pass. Do not mutate the
    // runtime widget unless the complete property set is valid.
    if (errors.size() != initialErrorCount) return false;

    // Apply only after the complete serialized state has passed validation.
    widget.layoutStyle() = parsedLayout;
    widget.markLayoutDirty();

    for (auto& [property, value] : convertedProperties) {
        widget.setProperty(
            property->name,
            std::move(value),
            property->serializable,
            property->affectsLayout);
    }

    // Missing descriptor properties return to their declared defaults. A
    // serializable property without a default is removed; runtime-only values survive.
    for (const PropertyDescriptor& property : descriptor->properties) {
        if (node.properties.contains(property.name)) continue;
        if (property.hasDefault) {
            widget.setProperty(
                property.name,
                property.defaultValue,
                property.serializable,
                property.affectsLayout);
        } else if (const Property* current = widget.property(property.name);
                   current != nullptr && current->serializable) {
            widget.removeProperty(property.name);
        }
    }

    if (const Property* enabled = widget.property("enabled")) {
        if (const auto* value = std::get_if<bool>(&enabled->value)) {
            widget.setEnabled(*value);
        }
    }
    return true;
}

std::unique_ptr<Widget> WidgetFactory::createNodeShell(
    const NodeData& node,
    std::vector<std::string>& errors) const {
    const WidgetDescriptor* descriptor = registry_.find(node.type);
    if (!descriptor) {
        errors.push_back("Node '" + node.id + "': unknown widget type '" + node.type + "'");
        return nullptr;
    }

    std::unique_ptr<Widget> widget = descriptor->creator(node.id);
    if (!widget) {
        errors.push_back("Widget creator returned null for type '" + node.type + "'");
        return nullptr;
    }
    if (!updateNode(node, *widget, errors)) return nullptr;
    return widget;
}

std::unique_ptr<Widget> WidgetFactory::createNode(const NodeData& node, RuntimeTree& result) const {
    if (result.nodes.contains(node.id)) {
        result.errors_.push_back("Duplicate runtime node id '" + node.id + "'");
        return nullptr;
    }

    std::unique_ptr<Widget> widget = createNodeShell(node, result.errors_);
    if (!widget) return nullptr;
    result.nodes.emplace(node.id, widget.get());

    for (const NodeData& child : node.children) {
        auto runtimeChild = createNode(child, result);
        if (!runtimeChild) continue;
        try {
            widget->addChild(std::move(runtimeChild));
        } catch (const std::exception& exception) {
            result.errors_.push_back("Node '" + node.id + "': " + exception.what());
        }
    }
    return widget;
}

RuntimeTree WidgetFactory::createSubtree(const NodeData& node) const {
    RuntimeTree result;
    result.root = createNode(node, result);
    if (!result.errors_.empty()) {
        result.root.reset();
        result.nodes.clear();
    }
    return result;
}

bool WidgetFactory::updateLayer(
    const LayerData& layer,
    Widget& widget,
    const Rect& pageBounds,
    std::vector<std::string>& errors) const {
    if (widget.type() != "Layer" || widget.key() != layer.id) {
        errors.push_back("Runtime layer does not match document layer '" + layer.id + "'");
        return false;
    }

    LayoutStyle parsedLayout;
    parsedLayout.bounds = pageBounds;
    std::string layoutError;
    if (!parseLayout(layer.layout, parsedLayout, layoutError, layer.id)) {
        errors.push_back("Layer '" + layer.id + "': " + layoutError);
        return false;
    }

    widget.layoutStyle() = parsedLayout;
    widget.markLayoutDirty();
    widget.setZIndex(layer.zIndex);
    widget.setProperty("clip", layer.clip, true, false);
    return true;
}

RuntimeTree WidgetFactory::createLayerSubtree(const LayerData& layer, const Rect& pageBounds) const {
    RuntimeTree result;
    result.root = std::make_unique<Widget>("Layer", layer.id);
    if (!updateLayer(layer, *result.root, pageBounds, result.errors_)) {
        result.root.reset();
        return result;
    }

    for (const NodeData& node : layer.children) {
        auto child = createNode(node, result);
        if (!child) continue;
        try {
            result.root->addChild(std::move(child));
        } catch (const std::exception& exception) {
            result.errors_.push_back("Layer '" + layer.id + "': " + exception.what());
        }
    }
    if (!result.errors_.empty()) {
        result.root.reset();
        result.nodes.clear();
    }
    return result;
}

RuntimeTree WidgetFactory::create(const UIDocument& document, const std::string& pageId) const {
    RuntimeTree result;
    const PageData* page = document.findPage(pageId);
    if (!document.isLoaded()) {
        result.errors_.push_back("UIDocument is not loaded");
        return result;
    }
    if (!page) {
        result.errors_.push_back("Page not found: " + pageId);
        return result;
    }

    result.root = std::make_unique<Widget>("Page", page->id);
    const Json designSize = document.data().designSize;
    if (designSize.is_array() && designSize.size() == 2 &&
        designSize[0].is_number() && designSize[1].is_number()) {
        result.root->layoutStyle().bounds = Rect{
            0.0f, 0.0f, designSize[0].get<float>(), designSize[1].get<float>()};
    }

    const Rect pageBounds = result.root->layoutStyle().bounds;
    for (const LayerData& layer : page->layers) {
        RuntimeTree layerTree = createLayerSubtree(layer, pageBounds);
        if (!layerTree.valid()) {
            result.errors_.insert(result.errors_.end(), layerTree.errors().begin(), layerTree.errors().end());
            continue;
        }

        Widget* layerWidget = layerTree.root.get();
        result.layers.emplace(layer.id, layerWidget);
        result.nodes.insert(layerTree.nodes.begin(), layerTree.nodes.end());
        try {
            result.root->addChild(std::move(layerTree.root));
        } catch (const std::exception& exception) {
            result.errors_.push_back("Page '" + page->id + "': " + exception.what());
        }
    }

    if (!result.errors_.empty()) {
        result.root.reset();
        result.nodes.clear();
        result.layers.clear();
    }
    return result;
}

} // namespace tuneui
