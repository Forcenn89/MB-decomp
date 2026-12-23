#pragma once

#include "level_data.hpp"
#include "../screen_layout.hpp"
#include "../x_model.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace magebros::vulkan {

struct SceneBitmap {
    std::uint32_t width=0,height=0;
    std::vector<std::uint32_t> pixels; // 0xAARRGGBB, top to bottom
    std::uint32_t pixelScale=1; // Physical texture pixels per logical HUD pixel.
};
struct SceneVertex {
    std::array<float,3> position{};
    std::array<float,2> uv{};
    std::array<float,4> color{};
    // Models carry smoothed normals and the original material emission.
    // The fragment shader interpolates the normals for continuous surface light.
    std::array<float,3> normal{};
    std::array<float,3> emissive{};
};
struct SceneMeshRange { std::uint16_t resource=0;std::uint32_t firstIndex=0,indexCount=0;bool particle=false,screenSpace=false; };
struct SceneDraw {
    std::uint16_t resource=0;
    std::array<float,3> position{};
    float yaw=0,pitch=0,roll=0,scale=1,alpha=1;
    bool white=false,screenSpace=false;
    float scaleX=1.0f,scaleY=1.0f,scaleZ=1.0f;
    HudAnchor anchor=HudAnchor::Center;
    std::array<float,4> clipXZ{{-.5f,.5f,-.5f,.5f}};bool clipEnabled=false;
};
constexpr std::uint16_t ParticleResource(std::uint16_t id,std::uint16_t frame=0){
    return static_cast<std::uint16_t>(0x8000u|(static_cast<std::uint32_t>(id)<<4)|(frame&0x0fu));
}
constexpr std::uint16_t HudResource(std::uint16_t id,std::uint16_t frame=0){
    return static_cast<std::uint16_t>(0x4000u|(static_cast<std::uint32_t>(id)<<4)|(frame&0x0fu));
}
enum class LayerBlend { Opaque, Alpha, Additive };
struct SceneScrollLayer {
    std::uint32_t firstIndex=0,indexCount=0;
    std::array<float,4> uvRegion{}; // Scale U/V, then atlas origin U/V.
    float uPerFrame=0,vPerFrame=0,alpha=1;
    LayerBlend blend=LayerBlend::Opaque;
};
using SceneBitmapSizes=std::unordered_map<std::uint16_t,std::array<std::uint32_t,2>>;
struct SceneData {
    std::vector<SceneVertex> vertices;
    std::vector<std::uint32_t> indices;
    std::uint32_t opaqueIndexCount=0;
    std::uint32_t dynamicIndexCount=0;
    std::uint32_t scrollIndexCount=0;
    std::vector<SceneScrollLayer> scrollLayers;
    std::vector<SceneMeshRange> dynamicMeshes;
    SceneBitmapSizes bitmapSizes;
    std::uint32_t textureWidth=0,textureHeight=0;
    std::vector<std::uint8_t> rgba;
    int rows=0;
    bool fitMenuViewport=false;
};
using SceneBitmapLoader=std::function<SceneBitmap(std::uint16_t)>;
using SceneModelLoader=std::function<RenderModel(std::uint16_t)>;

// Builds terrain and immutable meshes used by the gameplay renderer.
bool BuildLevelScene(const LevelData& level,bool singlePlayer,const SceneBitmapLoader&,
                     const SceneModelLoader&,SceneData& result,std::string& error,
                     const std::array<SceneBitmap,4>* playerLabels=nullptr,
                     const std::array<SceneBitmap,4>* wandLabels=nullptr,
                     const std::array<SceneBitmap,34>* pauseMenuLabels=nullptr);
std::array<float,16> LevelCameraMatrix(float lookAtZ,std::uint32_t width,std::uint32_t height,float lookAtY=120.0f);

} // namespace magebros::vulkan
