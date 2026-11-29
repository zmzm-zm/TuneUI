#pragma once

#include <cstdint>
#include <string>
#include <variant>

#include <tuneui/render/Math.h>

namespace tuneui {

/** Runtime value types supported by the retained UI property system. */
enum class PropertyType {
    Boolean,
    Integer,
    Number,
    String,
    Vec2,
    Color,
    Rect,
};

/** A serializable or runtime-only value attached to a Widget. */
using PropertyValue = std::variant<bool, std::int64_t, double, std::string, Vec2, Color, Rect>;

/** Describes one named Widget property and whether it belongs in serialized state. */
struct Property {
    std::string name;
    PropertyValue value;
    bool serializable = true;
    bool affectsLayout = false;

    /** Returns the value's runtime type. */
    PropertyType type() const;
};

} // namespace tuneui
