#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace magebros::vulkan {

struct PixelSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    constexpr bool operator==(PixelSize other) const {
        return width == other.width && height == other.height;
    }
    constexpr bool operator!=(PixelSize other) const { return !(*this == other); }
};

inline constexpr PixelSize kMenuSize{640, 480};

struct FpsPosition {
    int labelX, numberX, y;
};

inline constexpr FpsPosition PlaceFps(int labelWidth, int labelHeight, int digitWidth) {
    constexpr int rightMargin = 6;
    constexpr int bottomMargin = 4;
    constexpr int gap = 1;
    const int numberX = static_cast<int>(kMenuSize.width) - rightMargin - 3 * digitWidth;
    return {numberX - gap - labelWidth, numberX,
            static_cast<int>(kMenuSize.height) - bottomMargin - labelHeight};
}

struct PixelRect {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    PixelSize size{};
};

inline PixelRect FitRectangle(PixelSize source, PixelSize target) {
    if (!source.width || !source.height || !target.width || !target.height) return {};

    const auto widthTimesHeight = std::uint64_t(target.width) * source.height;
    const auto heightTimesWidth = std::uint64_t(target.height) * source.width;
    PixelSize size = target;
    if (widthTimesHeight > heightTimesWidth) {
        size.width = (std::max)(1u, static_cast<std::uint32_t>(heightTimesWidth / source.height));
    } else {
        size.height = (std::max)(1u, static_cast<std::uint32_t>(widthTimesHeight / source.width));
    }
    return {(target.width - size.width) / 2, (target.height - size.height) / 2, size};
}

enum class HudAnchor : std::uint8_t { Center, TopLeft, TopRight, BottomRight, FullScreen, Count };

inline std::array<float, 16> HudProjection(PixelSize output, HudAnchor anchor) {
    const float width = static_cast<float>((std::max)(1u, output.width));
    const float height = static_cast<float>((std::max)(1u, output.height));
    const float scale = (std::min)(width / kMenuSize.width, height / kMenuSize.height);
    const float spareX = width - kMenuSize.width * scale;
    const float spareY = height - kMenuSize.height * scale;
    float x = 0.0f, y = 0.0f;
    if (anchor == HudAnchor::Center) {
        x = spareX * 0.5f;
        y = spareY * 0.5f;
    } else if (anchor == HudAnchor::TopRight || anchor == HudAnchor::BottomRight) {
        x = spareX;
        if (anchor == HudAnchor::BottomRight) y = spareY;
    }
    // A solid tint may fill the whole output. Sprites use the same pixel
    // scale along both axes, including when the 3D target is scaled later.
    const float sx = anchor == HudAnchor::FullScreen ? width / kMenuSize.width : scale;
    const float sy = anchor == HudAnchor::FullScreen ? height / kMenuSize.height : scale;
    return {{2.0f * sx / width, 0, 0, 0, 0, 2.0f * sy / height, 0, 0,
             0, 0, 1, 0, 2.0f * x / width - 1.0f, 2.0f * y / height - 1.0f, 0, 1}};
}

} // namespace magebros::vulkan
