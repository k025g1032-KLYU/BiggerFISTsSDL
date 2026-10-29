#include "Rendering/UiRenderer.h"

void UiDrawList::Image(std::string_view name, float x, float y, float width,
    float height, UiColor color, bool cropStory) {
    commands_.push_back({std::string(name), x, y, width, height,
        0.0f, 0.0f, 1.0f, 1.0f, color, cropStory});
    commands_.back().placement = placement_;
}

void UiDrawList::Rectangle(float x, float y, float width, float height, UiColor color) {
    Image("white1x1.png", x, y, width, height, color);
}

void UiDrawList::RotatedRectangle(float centerX, float centerY,
    float width, float height, float radians, UiColor color) {
    Image("white1x1.png", centerX - width * 0.5f,
        centerY - height * 0.5f, width, height, color);
    commands_.back().rotationRadians = radians;
}

void UiDrawList::ImageFrame(std::string_view name, float x, float y,
    float width, float height, int columns, int frame) {
    if (columns <= 0) return;
    commands_.push_back({std::string(name), x, y, width, height,
        static_cast<float>(frame % columns) / columns, 0.0f,
        1.0f / columns, 1.0f, {}, false});
    commands_.back().placement = placement_;
}

void UiDrawList::Text(std::string_view value, float x, float y, float scale, UiColor color) {
    const float glyphWidth = 9.0f * scale;
    const float glyphHeight = 18.0f * scale;
    const auto appendGlyphs = [&](float startX, float startY, UiColor tint) {
        float glyphX = startX;
        float glyphY = startY;
        for (const unsigned char glyph : value) {
            if (glyph == '\n') {
                glyphX = startX;
                glyphY += glyphHeight;
                continue;
            }
            if (glyph < 32 || glyph > 126) {
                glyphX += glyphWidth;
                continue;
            }
            const int index = glyph - 32;
            const int column = index % 14;
            const int row = index / 14;
            commands_.push_back({"debugfont.png", glyphX, glyphY,
                glyphWidth, glyphHeight, column * 9.0f / 128.0f,
                row * 18.0f / 128.0f, 9.0f / 128.0f, 18.0f / 128.0f,
                tint, false});
            commands_.back().placement = placement_;
            glyphX += glyphWidth;
        }
    };
    if (textShadowEnabled_)
        appendGlyphs(x + 1.0f, y + 1.0f,
            {0.02f, 0.03f, 0.04f, color.a * 0.78f});
    appendGlyphs(x, y, color);
}
