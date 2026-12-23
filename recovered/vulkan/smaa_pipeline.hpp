#pragma once
#include <vulkan/vulkan.h>
#include <vector>
#include <cstdint>
namespace magebros::vulkan {
class SmaaPipeline {
 struct Image {VkImage image{};VkDeviceMemory memory{};VkImageView view{};};
 VkDevice device_{};VkPhysicalDevice physical_{};VkExtent2D size_{};
 Image edges_,weights_,area_,search_;
 VkImageView sourceView_{};VkSampler sampler_{};
 VkDescriptorSetLayout descriptorLayout_{};VkDescriptorPool pool_{};VkDescriptorSet sets_[3]{};
 VkPipelineLayout layout_{};VkRenderPass passes_[3]{};VkPipeline pipelines_[3]{};
 VkShaderModule vertex_{},fragment_{};
 std::vector<VkImageView> outputs_;std::vector<VkFramebuffer> frames_[3];
 void CreateImage(Image&,VkFormat,unsigned,unsigned,VkImageUsageFlags);
 void Upload(Image&,const unsigned char*,unsigned,VkCommandPool,VkQueue);
 void DestroyImage(Image&);void Destroy();
public:
 SmaaPipeline(VkPhysicalDevice,VkDevice,VkCommandPool,VkQueue,VkFormat,VkExtent2D,VkImage,
   const std::vector<VkImage>&,const std::vector<std::uint32_t>&,const std::vector<std::uint32_t>&,bool offscreen=false);
 ~SmaaPipeline(){Destroy();}
 SmaaPipeline(const SmaaPipeline&)=delete;
 void Record(VkCommandBuffer,unsigned) const;
};
}
