#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>

#include <tuneui/render/Math.h>
#include <tuneui/render/Texture.h>

namespace tuneui {

class Renderer;

/** A baked bitmap font. Load and destroy it while a valid GL context exists. */
class Font {
public:
    static constexpr int FirstCharacter = 32;
    static constexpr int CharacterCount = 96; // ASCII 32..127

    Font() = default;
    ~Font() = default;
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;
    Font(Font&&) noexcept = default;
    Font& operator=(Font&&) noexcept = default;

    /** Loads a TrueType/OpenType file and bakes an ASCII atlas at pixelHeight. */
    bool loadFromFile(const std::string& path, float pixelHeight);
    void destroy();
    bool isValid() const { return texture_.id() != 0; }
    float pixelHeight() const { return pixelHeight_; }
    float lineHeight() const { return lineHeight_; }

    /** Draws text with x/y as the top-left origin. Unsupported chars become '?'. */
    void drawText(Renderer& renderer, std::string_view text, float x, float y,
                  const Color& color = Color(1.0f), float scale = 1.0f,
                  float maxWidth = 0.0f) const;

    /** Measures a single line in logical pixels at the requested scale. */
    float measureText(std::string_view text, float scale = 1.0f) const;

private:
    struct Glyph {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
        float advance = 0;
        float xOffset = 0, yOffset = 0;
    };

    std::array<Glyph, CharacterCount> glyphs_{};
    Texture texture_;
    float pixelHeight_ = 0.0f;
    float lineHeight_ = 0.0f;
    float ascent_ = 0.0f;
};

/** Owns fonts by stable application-defined IDs and caches loaded atlases. */
class FontManager {
public:
    bool load(const std::string& id, const std::string& path, float pixelHeight);
    Font* find(const std::string& id);
    const Font* find(const std::string& id) const;
    bool unload(const std::string& id);
    void clear();

private:
    std::unordered_map<std::string, std::unique_ptr<Font>> fonts_;
};

} // namespace tuneui
