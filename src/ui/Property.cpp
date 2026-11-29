#include <tuneui/ui/Property.h>

#include <type_traits>

namespace tuneui {

PropertyType Property::type() const {
    return std::visit([](const auto& item) {
        using T = std::decay_t<decltype(item)>;
        if constexpr (std::is_same_v<T, bool>) return PropertyType::Boolean;
        else if constexpr (std::is_same_v<T, std::int64_t>) return PropertyType::Integer;
        else if constexpr (std::is_same_v<T, double>) return PropertyType::Number;
        else if constexpr (std::is_same_v<T, std::string>) return PropertyType::String;
        else if constexpr (std::is_same_v<T, Vec2>) return PropertyType::Vec2;
        else if constexpr (std::is_same_v<T, Color>) return PropertyType::Color;
        else return PropertyType::Rect;
    }, value);
}

} // namespace tuneui
