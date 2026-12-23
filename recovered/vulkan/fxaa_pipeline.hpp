#pragma once

#include <vulkan/vulkan.h>
#include <cstdint>
#include <vector>
#include "dynamic_lights.hpp"

namespace magebros::vulkan {

class FxaaPipeline {
public:
    FxaaPipeline(VkPhysicalDevice,VkDevice, VkFormat, VkExtent2D, VkExtent2D sourceExtent, VkImage, VkImage depth, VkImageView depthView,VkImageView normalView,
                 const std::vector<VkImage>&,
                 const std::vector<std::uint32_t>&,
                 const std::vector<std::uint32_t>&, bool fxaa, bool ambientOcclusion, bool offscreen=false,
                 bool aoPass=false, VkImageView aoView=VK_NULL_HANDLE);
    ~FxaaPipeline();
    FxaaPipeline(const FxaaPipeline&) = delete;
    FxaaPipeline& operator=(const FxaaPipeline&) = delete;
    void Record(VkCommandBuffer, std::uint32_t imageIndex,const LightFrame& lights={}) const;
    VkImageView OutputView() const { return outputViews_.empty() ? VK_NULL_HANDLE : outputViews_[0]; }
private:
    void Destroy() noexcept;
    VkDevice device_ = VK_NULL_HANDLE;
    VkBuffer lightBuffer_{};VkDeviceMemory lightMemory_{};void* lightData_=nullptr;
    VkExtent2D extent_{};
    VkExtent2D sourceExtent_{};
    VkImage source_ = VK_NULL_HANDLE;
    VkImage depth_ = VK_NULL_HANDLE;
    VkImageView depthView_ = VK_NULL_HANDLE; // Owned by LevelPipeline
    bool fxaa_=false, ambientOcclusion_=false, aoPass_=false;
    VkImageView sourceView_ = VK_NULL_HANDLE;
    VkSampler sampler_ = VK_NULL_HANDLE;
    VkSampler depthSampler_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptorLayout_ = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;
    VkDescriptorSet descriptorSet_ = VK_NULL_HANDLE;
    VkRenderPass pass_ = VK_NULL_HANDLE;
    std::vector<VkImageView> outputViews_;
    std::vector<VkFramebuffer> framebuffers_;
    VkShaderModule vertex_ = VK_NULL_HANDLE, fragment_ = VK_NULL_HANDLE;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
};

} // namespace magebros::vulkan
