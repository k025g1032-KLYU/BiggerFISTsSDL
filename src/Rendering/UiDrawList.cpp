#include "Rendering/UiRenderer.h"

#include "Rendering/UiLayout.h"

#include <algorithm>
#include <limits>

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

void UiDrawList::Text(std::string_view value, float x, float y, float scale,
    UiColor color, UiTextStyle style) {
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
            commands_.back().textStyle = style;
            glyphX += glyphWidth;
        }
    };
    if (textShadowEnabled_ && style == UiTextStyle::Default)
        appendGlyphs(x + 1.0f, y + 1.0f,
            {0.02f, 0.03f, 0.04f, color.a * 0.78f});
    appendGlyphs(x, y, color);
}

void UiDrawList::MoveRangeTowardCenter(std::size_t firstCommand,
    int outputWidth, int outputHeight, float travelProgress) {
    if (firstCommand >= commands_.size() || travelProgress >= 1.0f ||
        outputWidth <= 0 || outputHeight <= 0) return;
    const UiLayout layout(static_cast<float>(outputWidth),
        static_cast<float>(outputHeight));
    float left = std::numeric_limits<float>::max();
    float top = std::numeric_limits<float>::max();
    float right = std::numeric_limits<float>::lowest();
    float bottom = std::numeric_limits<float>::lowest();
    for (std::size_t index = firstCommand; index < commands_.size(); ++index) {
        const UiBounds bounds = layout.Map(commands_[index]);
        left = std::min(left, bounds.left);
        top = std::min(top, bounds.top);
        right = std::max(right, bounds.left + bounds.width);
        bottom = std::max(bottom, bounds.top + bounds.height);
    }
    const float remaining = 1.0f - std::clamp(travelProgress, 0.0f, 1.0f);
    const float offsetX = (layout.width * 0.5f - (left + right) * 0.5f) * remaining;
    const float offsetY = (layout.height * 0.5f - (top + bottom) * 0.5f) * remaining;
    for (std::size_t index = firstCommand; index < commands_.size(); ++index) {
        UiCommand& command = commands_[index];
        const UiBounds bounds = layout.Map(command);
        command.x = (bounds.left + offsetX - layout.safeOffsetX) / layout.safeScale;
        command.y = (bounds.top + offsetY - layout.safeOffsetY) / layout.safeScale;
        command.placement = UiPlacement::Safe;
    }
}
