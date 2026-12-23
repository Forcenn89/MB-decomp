#pragma once

#include <array>
#include <cstdint>

namespace magebros::vulkan {
// Normal/selected text for Player1, followed by normal/selected Player2.
inline constexpr std::array<std::uint16_t,4> kPlayerCharacterLabelIds{{760,761,762,763}};
inline constexpr std::array<std::uint16_t,4> kPlayerWandLabelIds{{764,765,766,767}};
// Menu labels stored as normal/selected pairs; pause sprites use 800..830 and 844..854.
inline constexpr std::array<std::uint16_t,34> kPauseMenuLabelIds{{768,769,770,771,772,773,774,775,776,777,778,779,780,781,782,783,784,785,786,787,788,789,790,791,792,793,794,795,796,797,840,841,842,843}};
} // namespace magebros::vulkan
