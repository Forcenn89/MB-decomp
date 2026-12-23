#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace magebros::vulkan {

// The original game stores text .x models in RT_RCDATA resources.  These
// structures deliberately do not depend on DirectX or on a window system.
struct ModelMaterial {
    std::string name;
    std::array<float, 4> diffuse{};
    float power = 0.0f;
    std::array<float, 3> specular{};
    std::array<float, 3> emissive{};
};

struct ModelFace {
    std::vector<std::uint32_t> positionIndices;
    std::vector<std::uint32_t> normalIndices;
    std::uint32_t material = 0;
};

struct Model {
    std::string name;
    std::vector<std::array<float, 3>> positions;
    std::vector<std::array<float, 3>> normals;
    std::vector<ModelFace> faces;
    std::vector<ModelMaterial> materials;
};

// A render vertex contains the original material data and a smooth normal.
// Faces retain their winding, positions and material seams. Connected surface
// normals are averaged automatically, including duplicated exporter vertices.
struct ModelVertex {
    std::array<float, 3> position{};
    std::array<float, 3> normal{};
    std::array<float, 4> diffuse{};
    std::array<float, 3> emissive{};
};

struct RenderModel {
    std::vector<ModelVertex> vertices;
    std::vector<std::uint32_t> indices;
};

// Supported format: the text xof 0303txt 0032 models in the supplied game
// resources, including MeshNormals and MeshMaterialList. Unsupported
// extensions fail explicitly rather than silently losing geometry.
bool ParseTextModel(std::string_view input, Model& model, std::string& error);
bool BuildRenderModel(const Model& model, RenderModel& result, std::string& error);

} // namespace magebros::vulkan
