#pragma once

#include <algorithm>
#include <cstdint>

namespace magebros::vulkan {

struct BitmapSample {
    std::uint32_t first, second, fraction;
};

inline BitmapSample BilinearBitmapSample(std::uint32_t coordinate, std::uint32_t sourceSize,
                                         std::uint32_t destinationSize) {
    const double position = std::clamp((coordinate + 0.5) * sourceSize / destinationSize - 0.5,
                                       0.0, static_cast<double>(sourceSize - 1));
    const auto first = static_cast<std::uint32_t>(position);
    return {first, (std::min)(first + 1, sourceSize - 1),
            static_cast<std::uint32_t>((position - first) * 256.0 + 0.5)};
}

inline std::uint32_t MixBitmapRgb(std::uint32_t first, std::uint32_t second, std::uint32_t fraction) {
    // The red and blue channels can be interpolated together without carry.
    constexpr std::uint32_t redBlue = 0x00ff00ffu, green = 0x0000ff00u;
    const auto mix = [&](std::uint32_t mask, std::uint32_t rounding) {
        return (((first & mask) * (256u - fraction) + (second & mask) * fraction + rounding) >> 8) & mask;
    };
    return 0xff000000u | mix(redBlue, 0x00800080u) | mix(green, 0x00008000u);
}

} // namespace magebros::vulkan
