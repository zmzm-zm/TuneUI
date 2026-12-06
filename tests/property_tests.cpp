#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <variant>

#include <tuneui/ui/Property.h>

namespace tuneui {
namespace {

TEST(Property, MapsEveryVariantAlternativeToItsPropertyType) {
    const Property booleanProperty{"enabled", true};
    const Property integerProperty{"count", std::int64_t{42}};
    const Property numberProperty{"opacity", 0.75};
    const Property stringProperty{"title", std::string{"TuneUI"}};
    const Property vectorProperty{"position", Vec2{1.0f, 2.0f}};
    const Property colorProperty{"tint", Color{1.0f, 0.5f, 0.25f, 1.0f}};
    const Property rectProperty{"bounds", Rect{1.0f, 2.0f, 3.0f, 4.0f}};

    EXPECT_EQ(booleanProperty.type(), PropertyType::Boolean);
    EXPECT_EQ(integerProperty.type(), PropertyType::Integer);
    EXPECT_EQ(numberProperty.type(), PropertyType::Number);
    EXPECT_EQ(stringProperty.type(), PropertyType::String);
    EXPECT_EQ(vectorProperty.type(), PropertyType::Vec2);
    EXPECT_EQ(colorProperty.type(), PropertyType::Color);
    EXPECT_EQ(rectProperty.type(), PropertyType::Rect);
}

TEST(Property, KeepsSerializationAndLayoutMetadata) {
    Property property{"fontSize", 18.0, false, true};

    EXPECT_EQ(property.name, "fontSize");
    EXPECT_DOUBLE_EQ(std::get<double>(property.value), 18.0);
    EXPECT_FALSE(property.serializable);
    EXPECT_TRUE(property.affectsLayout);
}

} // namespace
} // namespace tuneui
