#pragma once

#include "scene_data.hpp"
#include <vulkan/vulkan.h>

namespace magebros::vulkan {

struct alignas(16) GeometryShadowFrame {
    std::array<float,16> worldFromClip{},lightMatrix{};
    // enabled, inverse map size, receiver depth tolerance, direct-light strength
    std::array<float,4> parameters{},eyePosition{}; // eyePosition.w: world units per shadow texel.
    // Width, height, Z and enabled for the original level's first boundary wall.
    std::array<float,4> startWall{};
};
static_assert(sizeof(GeometryShadowFrame)==176,"Geometry shadow uniform layout");

class LevelPipeline {
public:
    LevelPipeline(VkPhysicalDevice,VkDevice,VkQueue,VkCommandPool,VkFormat,VkExtent2D,PixelSize output,
                  const std::vector<VkImage>&,const std::vector<std::uint32_t>&,
                  const std::vector<std::uint32_t>&,const SceneData&,bool offscreen,bool excludeHud=false,bool overlayOnly=false,bool sampleDepth=false,bool shadowOnly=false,VkImageView shadowView=VK_NULL_HANDLE,float textureAnisotropy=1.0f);
    ~LevelPipeline();
    LevelPipeline(const LevelPipeline&)=delete;
    LevelPipeline& operator=(const LevelPipeline&)=delete;
    void Record(VkCommandBuffer,std::uint32_t,const std::array<float,16>&,const std::vector<SceneDraw>&,
                PixelSize output,std::uint32_t clearColor,double animationTicks,const GeometryShadowFrame& shadows={}) const;
    VkImageView NormalView() const { return normalView_; }
    VkImage DepthImage() const { return depthImage_; }
    VkImageView DepthView() const { return depthView_; }
private:
    void Create(VkPhysicalDevice,VkQueue,VkCommandPool,VkFormat,PixelSize output,const std::vector<VkImage>&,
                const std::vector<std::uint32_t>&,const std::vector<std::uint32_t>&,const SceneData&,bool offscreen);
    void Destroy() noexcept;
    VkDevice device_=VK_NULL_HANDLE;
    VkExtent2D extent_{};
    bool fitMenuViewport_=false;
    bool excludeHud_=false,overlayOnly_=false,sampleDepth_=false,shadowOnly_=false;
    float textureAnisotropy_=1.0f; // The owner enables samplerAnisotropy on the logical device.
    std::vector<VkImageView> colorViews_;
    VkImage normalImage_{};VkDeviceMemory normalMemory_{};VkImageView normalView_{};
    VkImage depthImage_=VK_NULL_HANDLE;
    VkDeviceMemory depthMemory_=VK_NULL_HANDLE;
    VkImageView depthView_=VK_NULL_HANDLE;
    VkImage textureImage_=VK_NULL_HANDLE;
    VkDeviceMemory textureMemory_=VK_NULL_HANDLE;
    VkImageView textureView_=VK_NULL_HANDLE;
    VkSampler sampler_=VK_NULL_HANDLE;
    VkImageView shadowView_=VK_NULL_HANDLE; // Borrowed from the depth-only shadow pass.
    VkSampler shadowSampler_=VK_NULL_HANDLE;
    VkBuffer shadowBuffer_=VK_NULL_HANDLE;
    VkDeviceMemory shadowMemory_=VK_NULL_HANDLE;
    void* shadowData_=nullptr;
    VkDescriptorSetLayout descriptorLayout_=VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool_=VK_NULL_HANDLE;
    VkDescriptorSet descriptorSet_=VK_NULL_HANDLE;
    VkRenderPass pass_=VK_NULL_HANDLE;
    std::vector<VkFramebuffer> framebuffers_;
    VkShaderModule vertexShader_=VK_NULL_HANDLE,fragmentShader_=VK_NULL_HANDLE;
    VkPipelineLayout layout_=VK_NULL_HANDLE;
    VkPipeline opaquePipeline_=VK_NULL_HANDLE,alphaPipeline_=VK_NULL_HANDLE,particlePipeline_=VK_NULL_HANDLE,shadowPipeline_=VK_NULL_HANDLE,hudPipeline_=VK_NULL_HANDLE;
    VkBuffer vertexBuffer_=VK_NULL_HANDLE,indexBuffer_=VK_NULL_HANDLE;
    VkDeviceMemory vertexMemory_=VK_NULL_HANDLE,indexMemory_=VK_NULL_HANDLE;
    std::uint32_t opaqueCount_=0;
    std::unordered_map<std::uint16_t,SceneMeshRange> dynamicMeshes_;
    std::vector<SceneScrollLayer> scrollLayers_;
};

} // namespace magebros::vulkan
