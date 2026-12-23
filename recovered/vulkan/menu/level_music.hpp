#pragma once
#include "../level/level_data.hpp"
#include <algorithm>
namespace magebros::vulkan {
inline int MusicForLevel(const LevelData& level) {
    const bool hasBoss=std::any_of(level.cells.begin(),level.cells.end(),[](const LevelCell& cell){return cell.object>='6'&&cell.object<='9';});
    return hasBoss?5:1+level.world;
}
}
