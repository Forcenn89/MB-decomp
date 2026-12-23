#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace magebros::vulkan {

struct LevelCell {
    char floor = '.';
    char object = '-';
};
struct LevelData {
    int world = 0;
    int level = 0;
    std::vector<char> walls;
    std::vector<LevelCell> cells;
    bool hasWater = false;
    int Height(int x, int z) const;
    int Rows() const { return static_cast<int>(walls.size()); }
};
struct TerrainVertex {
    std::array<float, 3> position{};
    std::array<float, 2> uv{};
};
struct TerrainMesh {
    std::uint16_t texture = 0;
    std::vector<TerrainVertex> vertices;
    std::vector<std::uint32_t> indices;
};
struct LevelObject {
    char type = '-';
    std::array<float, 3> position{};
};
struct LevelGeometry {
    TerrainMesh main;
    TerrainMesh underground;
    TerrainMesh goal;
    std::vector<LevelObject> objects;
};

std::uint16_t LevelResourceId(int world, int level);
bool ParseLevel(std::string_view bytes, int world, int level, LevelData& result, std::string& error);
bool BuildLevelGeometry(LevelData& level, LevelGeometry& result, std::string& error);

} // namespace magebros::vulkan
