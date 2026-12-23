#pragma once

#include "x_model.hpp"

#include <vulkan/vulkan.h>
#include <cstdint>
#include <vector>

namespace magebros::vulkan {

// An experimental mesh pass. It consumes real game model data, but does not
// implement the game's fixed-function materials, scene graph or animation.
class ModelPipeline {
public:
    ModelPipeline(VkPhysicalDevice physical, VkDevice device, VkFormat colorFormat,
                  VkExtent2D extent, const std::vector<VkImage>& images,
                  const std::vector<std::uint32_t>& vertexShader,
                  const std::vector<std::uint32_t>& fragmentShader,
                  const RenderModel& model);
    ~ModelPipeline();
    ModelPipeline(const ModelPipeline&) = delete;
    ModelPipeline& operator=(const ModelPipeline&) = delete;
    void Record(VkCommandBuffer command, std::uint32_t image, float angle) const;

private:
    void Destroy() noexcept;
    void Create(VkPhysicalDevice physical, VkFormat colorFormat,
                const std::vector<VkImage>& images,
                const std::vector<std::uint32_t>& vertexShader,
                const std::vector<std::uint32_t>& fragmentShader,
                const RenderModel& model);
    VkDevice device_ = VK_NULL_HANDLE;
    VkExtent2D extent_{};
    VkFormat depthFormat_ = VK_FORMAT_UNDEFINED;
    std::vector<VkImageView> colorViews_;
    VkImage depthImage_ = VK_NULL_HANDLE;
    VkDeviceMemory depthMemory_ = VK_NULL_HANDLE;
    VkImageView depthView_ = VK_NULL_HANDLE;
    VkRenderPass pass_ = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> framebuffers_;
    VkShaderModule vertexModule_ = VK_NULL_HANDLE;
    VkShaderModule fragmentModule_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
    VkBuffer vertexBuffer_ = VK_NULL_HANDLE;
    VkDeviceMemory vertexMemory_ = VK_NULL_HANDLE;
    VkBuffer indexBuffer_ = VK_NULL_HANDLE;
    VkDeviceMemory indexMemory_ = VK_NULL_HANDLE;
    std::uint32_t indexCount_ = 0;
    std::array<float, 3> center_{};
    float radius_ = 1.0f;
};

} // namespace magebros::vulkan
