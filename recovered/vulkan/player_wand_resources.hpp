#pragma once
#include <array>
#include <cstdint>

namespace magebros::vulkan {
// Pose order matches XHeroStatus::wandType * 2 + the firing frame.
inline constexpr std::array<std::uint16_t,12> kOriginalPlayerWands{{
    439,440,447,451,449,450,445,446,452,453,454,455}};
inline constexpr std::uint16_t kPlayerWandBase=1200;
constexpr std::uint16_t PlayerWandResource(unsigned player,unsigned pose) {
    return static_cast<std::uint16_t>(kPlayerWandBase+player*kOriginalPlayerWands.size()+pose);
}
constexpr int PlayerWandOwner(std::uint16_t resource) {
    return resource>=kPlayerWandBase&&resource<kPlayerWandBase+24?
        (resource-kPlayerWandBase)/12:-1;
}
constexpr unsigned PlayerWandPose(std::uint16_t resource) {
    return (resource-kPlayerWandBase)%12;
}
constexpr std::uint16_t OriginalPlayerWand(std::uint16_t resource) {
    return PlayerWandOwner(resource)>=0?kOriginalPlayerWands[PlayerWandPose(resource)]:resource;
}
constexpr std::uint16_t RemapPlayerWand(std::uint16_t resource,unsigned player) {
    for(unsigned pose=0;pose<kOriginalPlayerWands.size();++pose)
        if(resource==kOriginalPlayerWands[pose])return PlayerWandResource(player,pose);
    return resource;
}
} // namespace magebros::vulkan

