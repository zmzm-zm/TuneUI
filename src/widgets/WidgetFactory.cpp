#include <tuneui/widgets/WidgetFactory.h>

#include <array>
#include <cmath>
#include <stdexcept>

namespace tuneui {
namespace {
    bool readNumber(const Json& value, float& out) {
        if (!value.is_number()) return false;
        const double number = value.get<double>();
        if (!std::isfinite(number)) return false;
        out = static_cast<float>(number);
        return true;
    }

    bool convertValue(const Json& value, DescriptorValueType type, PropertyValue& out) {
        switch (type) {
            case DescriptorValueType::Boolean: if (!value.is_boolean()) return false;
                out = value.get<bool>();
                return true;
            case DescriptorValueType::Integer: if (!value.is_number_integer()) return false;
                out = value.get<std::int64_t>();
                return true;
            case DescriptorValueType::Number: if (!value.is_number()) return false;
                out = value.get<double>();
                return true;
            case DescriptorValueType::String: if (!value.is_string()) return false;
                out = value.get<std::string>();
                return true;
            case DescriptorValueType::Vec2:
            case DescriptorValueType::Color: {
                const std::size_t expected = type == DescriptorValueType::Vec2? 2: 4;
                if (!value.is_array() || value.size() != expected) return false;
                std::array<float, 4> v {};
                for (std::size_t i = 0; i < expected; ++i) if (!readNumber(value[i], v[i])) return false;
                if (type == DescriptorValueType::Vec2) out = Vec2(v[0], v[1]);
                else out = Color(v[0], v[1], v[2], v[3]);
                return true;
            }
            case DescriptorValueType::Rect: {
                if (!value.is_array() || value.size() != 4) return false;
                std::array<float, 4> v {};
                for (std::size_t i = 0; i < 4; ++i) if (!readNumber(value[i], v[i])) return false;
                out = Rect {v[0], v[1], v[2], v[3]};
                return true;
            }
        }
        return false;
    }

    void applyLayout(Widget& widget, const Json& layout, std::vector<std::string>& errors, const NodeId& id) {
        if (!layout.is_object()) {
            errors.push_back("Node '" + id + "': layout must be an object");
            return;
        }
        LayoutStyle& style = widget.layoutStyle();
        if (layout.contains("mode")) {
            const auto mode = layout["mode"];
            if (!mode.is_string()) errors.push_back("Node '" + id + "': layout.mode must be a string");
            else if (mode == "absolute") style.mode = LayoutMode::Absolute;
            else if (mode == "horizontal") style.mode = LayoutMode::Horizontal;
            else if (mode == "vertical") style.mode = LayoutMode::Vertical;
            else errors.push_back("Node '" + id + "': unsupported layout mode '" + mode.get<std::string>() + "'");
        }
        if (layout.contains("position") || layout.contains("size")) {
            const Json pos = layout.value("position", Json::array({0, 0}));
            const Json size = layout.value("size", Json::array({0, 0}));
            if (!pos.is_array() || pos.size() != 2 || !size.is_array() || size.size() != 2) {
                errors.push_back("Node '" + id + "': position and size must be [x,y] arrays");
            } else {
                float x = 0, y = 0, w = 0, h = 0;
                if (!readNumber(pos[0], x) || !readNumber(pos[1], y) || !readNumber(size[0], w) || !
                    readNumber(size[1], h))
                    errors.push_back(
                        "Node '" + id + "': position and size must contain finite numbers");
                else style.bounds = Rect {x, y, w, h};
            }
        }
        if (layout.contains("spacing")) {
            float spacing = 0;
            if (!readNumber(layout["spacing"], spacing))
                errors.push_back(
                    "Node '" + id + "': spacing must be a finite number");
            else style.spacing = spacing;
        }
    }
} // namespace

std::unique_ptr<Widget> WidgetFactory::createNode(const NodeData& node, RuntimeTree& result) const {
    const WidgetDescriptor* descriptor = registry_.find(node.type);
    if (!descriptor) {
        result.errors_.push_back("Node '" + node.id + "': unknown widget type '" + node.type + "'");
        return nullptr;
    }
    std::unique_ptr<Widget> widget = descriptor->creator(node.id);
    if (!widget) {
        result.errors_.push_back("Widget creator returned null for type '" + node.type + "'");
        return nullptr;
    }
    if (result.nodes.contains(node.id)) result.errors_.push_back("Duplicate runtime node id '" + node.id + "'");
    else result.nodes.emplace(node.id, widget.get());

    applyLayout(*widget, node.layout, result.errors_, node.id);
    for (const auto& [name, jsonValue] : node.properties.items()) {
        const PropertyDescriptor* property = descriptor->findProperty(name);
        if (!property) {
            result.errors_.push_back("Node '" + node.id + "': unknown property '" + name + "' for " + node.type);
            continue;
        }
        PropertyValue converted;
        if (!convertValue(jsonValue, property->type, converted)) {
            result.errors_.push_back("Node '" + node.id + "': invalid value type for property '" + name + "'");
            continue;
        }
        widget->setProperty(name, std::move(converted), property->serializable, property->affectsLayout);
    }
    for (const auto& property : descriptor->properties) {
        if (property.hasDefault && !widget->property(property.name))
            widget->setProperty(
                property.name,
                property.defaultValue,
                property.serializable,
                property.affectsLayout);
    }
    if (node.type == "Button") {
        if (const Property* enabled = widget->property("enabled")) {
            if (const auto* value = std::get_if<bool>(&enabled->value)) widget->setEnabled(*value);
        }
    }
    for (const NodeData& child : node.children) {
        auto runtimeChild = createNode(child, result);
        if (runtimeChild) {
            try {
                widget->addChild(std::move(runtimeChild));
            } catch (const std::exception& e) {
                result.errors_.push_back("Node '" + node.id + "': " + e.what());
            }
        }
    }
    return widget;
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
        result.root->layoutStyle().bounds = Rect {
            0.0f, 0.0f,
            designSize[0].get<float>(), designSize[1].get<float>()
        };
    }
    for (const LayerData& layer : page->layers) {
        auto layerWidget = std::make_unique<Widget>("Layer", layer.id);
        layerWidget->layoutStyle().bounds = result.root->layoutStyle().bounds;
        layerWidget->setZIndex(layer.zIndex);
        for (const NodeData& node : layer.children) {
            auto child = createNode(node, result);
            if (child) {
                try {
                    layerWidget->addChild(std::move(child));
                } catch (const std::exception& e) {
                    result.errors_.push_back("Layer '" + layer.id + "': " + e.what());
                }
            }
        }
        try {
            result.root->addChild(std::move(layerWidget));
        } catch (const std::exception& e) {
            result.errors_.push_back("Page '" + page->id + "': " + e.what());
        }
    }
    if (!result.errors_.empty()) {
        result.root.reset();
        result.nodes.clear();
    }
    return result;
}
} // namespace tuneui
