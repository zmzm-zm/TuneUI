#pragma once

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <tuneui/ui/Widget.h>

namespace tuneui {

enum class DescriptorValueType { Boolean, Integer, Number, String, Vec2, Color, Rect };

struct PropertyDescriptor {
    std::string name;
    DescriptorValueType type = DescriptorValueType::String;
    PropertyValue defaultValue = std::string{};
    bool hasDefault = false;
    bool serializable = true;
    bool affectsLayout = false;
    bool affectsPaint = true;
};

struct WidgetDescriptor {
    using Creator = std::function<std::unique_ptr<Widget>(const std::string&)>;
    std::string type;
    std::vector<PropertyDescriptor> properties;
    Creator creator;

    const PropertyDescriptor* findProperty(const std::string& name) const;
};

/** Registry of widget types that can be instantiated from UIDocument nodes. */
class WidgetRegistry {
public:
    bool registerWidget(WidgetDescriptor descriptor);
    bool unregisterWidget(const std::string& type);
    const WidgetDescriptor* find(const std::string& type) const;
    std::vector<std::string> registeredTypes() const;

private:
    std::unordered_map<std::string, WidgetDescriptor> descriptors_;
};

/** Registers the small set of built-in container/control types. */
void registerBuiltinWidgets(WidgetRegistry& registry);

} // namespace tuneui
