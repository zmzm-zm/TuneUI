#include <tuneui/render/Font.h>

#include <glad/glad.h>
#include <stb/stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <vector>

#include <tuneui/render/Renderer.h>

namespace tuneui {
namespace {
constexpr int AtlasWidth = 512;
constexpr int AtlasHeight = 512;
}

bool Font::loadFromFile(const std::string& path, float pixelHeight) {
    destroy();
    if (path.empty() || !std::isfinite(pixelHeight) || pixelHeight < 6.0f || pixelHeight > 128.0f)
        return false;

    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)), {});
    if (bytes.empty()) return false;

    stbtt_fontinfo info{};
    if (!stbtt_InitFont(&info, bytes.data(), stbtt_GetFontOffsetForIndex(bytes.data(), 0)))
        return false;

    std::vector<unsigned char> alpha(static_cast<std::size_t>(AtlasWidth * AtlasHeight), 0);
    std::array<stbtt_bakedchar, CharacterCount> baked{};
    const int bakedHeight = stbtt_BakeFontBitmap(bytes.data(), 0, pixelHeight,
        alpha.data(), AtlasWidth, AtlasHeight, FirstCharacter,
        CharacterCount, baked.data());
    if (bakedHeight <= 0) return false;

    std::vector<unsigned char> rgba(static_cast<std::size_t>(AtlasWidth * AtlasHeight * 4));
    for (std::size_t i = 0; i < alpha.size(); ++i) {
        rgba[i * 4 + 0] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = alpha[i];
    }
    if (!texture_.create(rgba.data(), AtlasWidth, AtlasHeight, false,
                         TextureFilter::Linear, TextureWrap::ClampToEdge))
        return false;

    int ascent = 0, descent = 0, lineGap = 0;
    stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
    const float scale = stbtt_ScaleForPixelHeight(&info, pixelHeight);
    ascent_ = static_cast<float>(ascent) * scale;
    lineHeight_ = static_cast<float>(ascent - descent + lineGap) * scale;
    pixelHeight_ = pixelHeight;

    for (int i = 0; i < CharacterCount; ++i) {
        const auto& source = baked[static_cast<std::size_t>(i)];
        auto& glyph = glyphs_[static_cast<std::size_t>(i)];
        glyph.x0 = static_cast<float>(source.x0);
        glyph.y0 = static_cast<float>(source.y0);
        glyph.x1 = static_cast<float>(source.x1);
        glyph.y1 = static_cast<float>(source.y1);
        glyph.u0 = static_cast<float>(source.x0) / AtlasWidth;
        glyph.v0 = static_cast<float>(source.y0) / AtlasHeight;
        glyph.u1 = static_cast<float>(source.x1) / AtlasWidth;
        glyph.v1 = static_cast<float>(source.y1) / AtlasHeight;
        glyph.advance = source.xadvance;
        glyph.xOffset = source.xoff;
        glyph.yOffset = source.yoff;
    }
    return true;
}

void Font::destroy() {
    texture_.destroy();
    glyphs_ = {};
    pixelHeight_ = lineHeight_ = ascent_ = 0.0f;
}

void Font::drawText(Renderer& renderer, std::string_view text, float x, float y,
                    const Color& color, float scale, float maxWidth) const {
    if (!isValid() || !std::isfinite(scale) || scale <= 0.0f) return;
    float penX = x;
    float baseline = y + ascent_ * scale;
    const float originX = x;
    for (unsigned char ch : text) {
        if (ch == '\n') {
            penX = originX;
            baseline += lineHeight_ * scale;
            continue;
        }
        if (ch == '\r') continue;
        if (ch == '\t') {
            const Glyph& space = glyphs_[0];
            penX += std::max(1.0f, space.advance * 4.0f) * scale;
            continue;
        }
        if (ch < FirstCharacter || ch >= FirstCharacter + CharacterCount) ch = '?';
        const Glyph& glyph = glyphs_[static_cast<std::size_t>(ch - FirstCharacter)];
        if (maxWidth > 0.0f && penX > originX && penX + glyph.advance * scale > originX + maxWidth) {
            penX = originX;
            baseline += lineHeight_ * scale;
        }
        const float width = glyph.x1 - glyph.x0;
        const float height = glyph.y1 - glyph.y0;
        if (width > 0.0f && height > 0.0f) {
            const Rect dst{penX + glyph.xOffset * scale,
                           baseline + glyph.yOffset * scale,
                           width * scale, height * scale};
            const Rect uv{glyph.u0, glyph.v0, glyph.u1 - glyph.u0, glyph.v1 - glyph.v0};
            renderer.drawTexturedRect(dst, uv, color, texture_.id());
        }
        penX += glyph.advance * scale;
    }
}

float Font::measureText(std::string_view text, float scale) const {
    if (!isValid() || !std::isfinite(scale) || scale <= 0.0f) return 0.0f;
    float lineWidth = 0.0f;
    float maxWidth = 0.0f;
    for (unsigned char ch : text) {
        if (ch == '\n') {
            maxWidth = std::max(maxWidth, lineWidth);
            lineWidth = 0.0f;
            continue;
        }
        if (ch == '\r') continue;
        if (ch == '\t') {
            lineWidth += glyphs_[0].advance * 4.0f;
            continue;
        }
        if (ch < FirstCharacter || ch >= FirstCharacter + CharacterCount) ch = '?';
        lineWidth += glyphs_[static_cast<std::size_t>(ch - FirstCharacter)].advance;
    }
    return std::max(maxWidth, lineWidth) * scale;
}

bool FontManager::load(const std::string& id, const std::string& path, float pixelHeight) {
    if (id.empty()) return false;
    auto font = std::make_unique<Font>();
    if (!font->loadFromFile(path, pixelHeight)) return false;
    fonts_.insert_or_assign(id, std::move(font));
    return true;
}

Font* FontManager::find(const std::string& id) {
    const auto it = fonts_.find(id);
    return it == fonts_.end() ? nullptr : it->second.get();
}

const Font* FontManager::find(const std::string& id) const {
    const auto it = fonts_.find(id);
    return it == fonts_.end() ? nullptr : it->second.get();
}

bool FontManager::unload(const std::string& id) { return fonts_.erase(id) != 0; }
void FontManager::clear() { fonts_.clear(); }

} // namespace tuneui
