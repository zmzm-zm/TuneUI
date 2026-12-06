#include <tuneui/widgets/WidgetRegistry.h>

#include <algorithm>
#include <utility>

namespace tuneui {
const PropertyDescriptor* WidgetDescriptor::findProperty(const std::string& name) const {
    const auto it = std::find_if(
        properties.begin(),
        properties.end(),
        [&](const auto& p) {
            return p.name == name;
        });
    return it == properties.end()? nullptr: &*it;
}

bool WidgetRegistry::registerWidget(WidgetDescriptor descriptor) {
    if (descriptor.type.empty() || !descriptor.creator) return false;
    for (std::size_t i = 0; i < descriptor.properties.size(); ++i) {
        if (descriptor.properties[i].name.empty()) return false;
        for (std::size_t j = i + 1; j < descriptor.properties.size(); ++j) if (descriptor.properties[i].name ==
            descriptor.properties[j].name) return false;
    }
    return descriptors_.emplace(descriptor.type, std::move(descriptor)).second;
}

bool WidgetRegistry::unregisterWidget(const std::string& type) {
    return descriptors_.erase(type) != 0;
}

const WidgetDescriptor* WidgetRegistry::find(const std::string& type) const {
    const auto it = descriptors_.find(type);
    return it == descriptors_.end()? nullptr: &it->second;
}

std::vector<std::string> WidgetRegistry::registeredTypes() const {
    std::vector<std::string> result;
    result.reserve(descriptors_.size());
    for (const auto& [name, descriptor] : descriptors_) {
        (void)descriptor;
        result.push_back(name);
    }
    std::sort(result.begin(), result.end());
    return result;
}

void registerBuiltinWidgets(WidgetRegistry& registry) {
    const auto creator = [](const std::string& type) {
        return [type](const std::string& key) {
            return std::make_unique<Widget>(type, key);
        };
    };
    auto add = [&](std::string type, std::vector<PropertyDescriptor> properties) {
        registry.registerWidget(WidgetDescriptor {type, std::move(properties), creator(type)});
    };
    add(
        "Panel",
        {
            {"background", DescriptorValueType::Color, Color(0.12f, 0.13f, 0.16f, 1.0f), true, true, false, true}
        });
    add(
        "Label",
        {
            {"text", DescriptorValueType::String, std::string {}, true, true, false, true},
            {"fontSize", DescriptorValueType::Number, 16.0, true, true, true, true},
            {"color", DescriptorValueType::Color, Color(1.0f), true, true, false, true},
            {"textAlign", DescriptorValueType::String, std::string("left"), true, true, false, true}
        });
    add(
        "Button",
        {
            {"text", DescriptorValueType::String, std::string {}, true, true, false, true},
            {"enabled", DescriptorValueType::Boolean, true, true, false, false, true},
            {"background", DescriptorValueType::Color, Color(0.18f, 0.36f, 0.68f, 1.0f), true, true, false, true},
            {"hoverBackground", DescriptorValueType::Color, Color(0.25f, 0.46f, 0.80f, 1.0f), true, true, false, true},
            {
                "pressedBackground", DescriptorValueType::Color, Color(0.12f, 0.28f, 0.55f, 1.0f), true, true, false,
                true
            },
            {
                "disabledBackground", DescriptorValueType::Color, Color(0.22f, 0.23f, 0.26f, 1.0f), true, true, false,
                true
            },
            {"textColor", DescriptorValueType::Color, Color(1.0f), true, true, false, true},
            {"fontSize", DescriptorValueType::Number, 16.0, true, true, true, true}
        });
}} // namespace tuneui
