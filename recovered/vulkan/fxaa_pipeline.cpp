#include "fxaa_pipeline.hpp"

#include <stdexcept>
#include <string>
#include <cstring>

namespace magebros::vulkan {
namespace {
void Check(VkResult result, const char* action) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(action) + " failed (Vulkan " +
                                 std::to_string(static_cast<int>(result)) + ")");
}
VkShaderModule Shader(VkDevice device, const std::vector<std::uint32_t>& code) {
    if (code.empty() || code[0] != 0x07230203u) throw std::runtime_error("Invalid FXAA shader.");
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = code.size() * sizeof(code[0]); info.pCode = code.data();
    VkShaderModule shader = VK_NULL_HANDLE;
    Check(vkCreateShaderModule(device, &info, nullptr, &shader), "Create FXAA shader");
    return shader;
}
}

FxaaPipeline::FxaaPipeline(VkPhysicalDevice physical,VkDevice device, VkFormat format, VkExtent2D extent, VkExtent2D sourceExtent, VkImage source, VkImage depth, VkImageView depthView,VkImageView normalView,
                           const std::vector<VkImage>& targets,
                           const std::vector<std::uint32_t>& vertex,
                           const std::vector<std::uint32_t>& fragment, bool fxaa, bool ambientOcclusion, bool offscreen, bool aoPass, VkImageView aoView)
    : device_(device), extent_(extent), sourceExtent_(sourceExtent), source_(source), depth_(depth), depthView_(depthView), fxaa_(fxaa), ambientOcclusion_(ambientOcclusion), aoPass_(aoPass) {
    try {
        if (!device_ || !source_ || !depth_ || !depthView_ || targets.empty() || !extent.width || !extent.height ||
            !sourceExtent.width || !sourceExtent.height)
            throw std::runtime_error("Invalid FXAA render targets.");
        VkImageViewCreateInfo view{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = source_; view.viewType = VK_IMAGE_VIEW_TYPE_2D; view.format = format;
        view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        view.subresourceRange.levelCount = 1; view.subresourceRange.layerCount = 1;
        Check(vkCreateImageView(device_, &view, nullptr, &sourceView_), "Create FXAA source view");

        VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        sampler.magFilter = VK_FILTER_LINEAR; sampler.minFilter = VK_FILTER_LINEAR;
        sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sampler.maxAnisotropy = 1.0f;
        Check(vkCreateSampler(device_, &sampler, nullptr, &sampler_), "Create FXAA sampler");
        sampler.magFilter=sampler.minFilter=VK_FILTER_NEAREST;
        Check(vkCreateSampler(device_, &sampler, nullptr, &depthSampler_), "Create AO depth sampler");

        VkBufferCreateInfo buffer{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};buffer.size=sizeof(LightFrame);buffer.usage=VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
        Check(vkCreateBuffer(device_,&buffer,nullptr,&lightBuffer_),"Create light buffer");VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device_,lightBuffer_,&req);
        VkPhysicalDeviceMemoryProperties props{};vkGetPhysicalDeviceMemoryProperties(physical,&props);unsigned type=props.memoryTypeCount;
        for(unsigned i=0;i<props.memoryTypeCount;++i)if((req.memoryTypeBits&(1u<<i))&&(props.memoryTypes[i].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT))==(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)){type=i;break;}
        if(type==props.memoryTypeCount)throw std::runtime_error("No host-visible light buffer memory.");
        VkMemoryAllocateInfo mem{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};mem.allocationSize=req.size;mem.memoryTypeIndex=type;
        Check(vkAllocateMemory(device_,&mem,nullptr,&lightMemory_),"Allocate light memory");Check(vkBindBufferMemory(device_,lightBuffer_,lightMemory_,0),"Bind light memory");Check(vkMapMemory(device_,lightMemory_,0,sizeof(LightFrame),0,&lightData_),"Map light memory");
        VkDescriptorSetLayoutBinding bindings[5]{};
        for (unsigned i=0;i<2;++i){bindings[i].binding=i;bindings[i].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[i].descriptorCount=1;bindings[i].stageFlags=VK_SHADER_STAGE_FRAGMENT_BIT;}
        VkDescriptorSetLayoutCreateInfo setLayout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        bindings[2]={2,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[3]={3,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[4]={4,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        setLayout.bindingCount = 5; setLayout.pBindings = bindings;
        Check(vkCreateDescriptorSetLayout(device_, &setLayout, nullptr, &descriptorLayout_), "Create FXAA descriptor layout");
        VkDescriptorPoolSize poolSize[2]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,4},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1}};
        VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool.maxSets = 1; pool.poolSizeCount = 2; pool.pPoolSizes = poolSize;
        Check(vkCreateDescriptorPool(device_, &pool, nullptr, &descriptorPool_), "Create FXAA descriptor pool");
        VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocate.descriptorPool = descriptorPool_; allocate.descriptorSetCount = 1;
        allocate.pSetLayouts = &descriptorLayout_;
        Check(vkAllocateDescriptorSets(device_, &allocate, &descriptorSet_), "Allocate FXAA descriptor set");
        VkDescriptorImageInfo imageInfo[2]{{sampler_,sourceView_,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {depthSampler_,depthView_,VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL}};
        VkWriteDescriptorSet writes[2]{};
        for(unsigned i=0;i<2;++i){writes[i].sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[i].dstSet=descriptorSet_;writes[i].dstBinding=i;writes[i].descriptorCount=1;
            writes[i].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[i].pImageInfo=&imageInfo[i];}
        vkUpdateDescriptorSets(device_,2,writes,0,nullptr);
        VkDescriptorBufferInfo lightInfo{lightBuffer_,0,sizeof(LightFrame)};VkWriteDescriptorSet lightWrite{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};lightWrite.dstSet=descriptorSet_;lightWrite.dstBinding=2;lightWrite.descriptorCount=1;lightWrite.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;lightWrite.pBufferInfo=&lightInfo;vkUpdateDescriptorSets(device_,1,&lightWrite,0,nullptr);
        VkDescriptorImageInfo normalInfo{depthSampler_,normalView,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet normalWrite{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};normalWrite.dstSet=descriptorSet_;normalWrite.dstBinding=3;normalWrite.descriptorCount=1;normalWrite.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;normalWrite.pImageInfo=&normalInfo;vkUpdateDescriptorSets(device_,1,&normalWrite,0,nullptr);
        VkDescriptorImageInfo aoInfo{depthSampler_,aoView ? aoView : sourceView_,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet aoWrite{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};aoWrite.dstSet=descriptorSet_;aoWrite.dstBinding=4;aoWrite.descriptorCount=1;aoWrite.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;aoWrite.pImageInfo=&aoInfo;vkUpdateDescriptorSets(device_,1,&aoWrite,0,nullptr);

        VkAttachmentDescription attachment{};
        attachment.format = format; attachment.samples = VK_SAMPLE_COUNT_1_BIT;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; attachment.finalLayout = offscreen?VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        VkAttachmentReference color{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription subpass{}; subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount = 1; subpass.pColorAttachments = &color;
        VkSubpassDependency dependency{};
        dependency.srcSubpass = VK_SUBPASS_EXTERNAL; dependency.dstSubpass = 0;
        dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        VkRenderPassCreateInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
        pass.attachmentCount = 1; pass.pAttachments = &attachment;
        pass.subpassCount = 1; pass.pSubpasses = &subpass;
        VkSubpassDependency dependencies[2]{dependency,{}};
        dependencies[1].srcSubpass=0;dependencies[1].dstSubpass=VK_SUBPASS_EXTERNAL;
        dependencies[1].srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependencies[1].dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT|VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dependencies[1].srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        dependencies[1].dstAccessMask=VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        pass.dependencyCount = 2; pass.pDependencies = dependencies;
        Check(vkCreateRenderPass(device_, &pass, nullptr, &pass_), "Create FXAA render pass");
        framebuffers_.reserve(targets.size()); outputViews_.reserve(targets.size());
        for (auto target : targets) {
            VkImageView targetView = VK_NULL_HANDLE;
            view.image = target;
            Check(vkCreateImageView(device_, &view, nullptr, &targetView), "Create FXAA output view");
            outputViews_.push_back(targetView);
            VkFramebufferCreateInfo framebuffer{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            framebuffer.renderPass = pass_; framebuffer.attachmentCount = 1; framebuffer.pAttachments = &targetView;
            framebuffer.width = extent.width; framebuffer.height = extent.height; framebuffer.layers = 1;
            VkFramebuffer handle = VK_NULL_HANDLE;
            Check(vkCreateFramebuffer(device_, &framebuffer, nullptr, &handle), "Create FXAA framebuffer");
            framebuffers_.push_back(handle);
        }

        vertex_ = Shader(device_, vertex); fragment_ = Shader(device_, fragment);
        VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout.setLayoutCount = 1; layout.pSetLayouts = &descriptorLayout_;
        VkPushConstantRange push{}; push.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; push.size = sizeof(float) * 4;
        layout.pushConstantRangeCount = 1; layout.pPushConstantRanges = &push;
        Check(vkCreatePipelineLayout(device_, &layout, nullptr, &layout_), "Create FXAA pipeline layout");
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = vertex_; stages[0].pName = "main";
        stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fragment_; stages[1].pName = "main";
        VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkViewport viewport{0, 0, static_cast<float>(extent.width), static_cast<float>(extent.height), 0, 1};
        VkRect2D scissor{{0, 0}, extent};
        VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewportState.viewportCount = 1; viewportState.pViewports = &viewport;
        viewportState.scissorCount = 1; viewportState.pScissors = &scissor;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL; raster.cullMode = VK_CULL_MODE_NONE;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; raster.lineWidth = 1;
        VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState blend{}; blend.colorWriteMask = 0xf;
        VkPipelineColorBlendStateCreateInfo blendState{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        blendState.attachmentCount = 1; blendState.pAttachments = &blend;
        VkGraphicsPipelineCreateInfo graphics{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        graphics.stageCount = 2; graphics.pStages = stages; graphics.pVertexInputState = &vertexInput;
        graphics.pInputAssemblyState = &assembly; graphics.pViewportState = &viewportState;
        graphics.pRasterizationState = &raster; graphics.pMultisampleState = &multisample;
        graphics.pColorBlendState = &blendState; graphics.layout = layout_; graphics.renderPass = pass_;
        Check(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &graphics, nullptr, &pipeline_), "Create FXAA pipeline");
    } catch (...) { Destroy(); throw; }
}

FxaaPipeline::~FxaaPipeline() { Destroy(); }
void FxaaPipeline::Destroy() noexcept {
    if (!device_) return;
    if(lightData_)vkUnmapMemory(device_,lightMemory_);
    if(lightBuffer_)vkDestroyBuffer(device_,lightBuffer_,nullptr);
    if(lightMemory_)vkFreeMemory(device_,lightMemory_,nullptr);
    if (pipeline_) vkDestroyPipeline(device_, pipeline_, nullptr);
    if (layout_) vkDestroyPipelineLayout(device_, layout_, nullptr);
    if (vertex_) vkDestroyShaderModule(device_, vertex_, nullptr);
    if (fragment_) vkDestroyShaderModule(device_, fragment_, nullptr);
    for (auto framebuffer : framebuffers_) if (framebuffer) vkDestroyFramebuffer(device_, framebuffer, nullptr);
    for (auto view : outputViews_) if (view) vkDestroyImageView(device_, view, nullptr);
    if (pass_) vkDestroyRenderPass(device_, pass_, nullptr);
    if (descriptorPool_) vkDestroyDescriptorPool(device_, descriptorPool_, nullptr);
    if (descriptorLayout_) vkDestroyDescriptorSetLayout(device_, descriptorLayout_, nullptr);
    if (sampler_) vkDestroySampler(device_, sampler_, nullptr);
    if (depthSampler_) vkDestroySampler(device_, depthSampler_, nullptr);
    if (sourceView_) vkDestroyImageView(device_, sourceView_, nullptr);
    device_ = VK_NULL_HANDLE;
}

void FxaaPipeline::Record(VkCommandBuffer command, std::uint32_t imageIndex,const LightFrame& lights) const {
    std::memcpy(lightData_,&lights,sizeof(lights));
    if (imageIndex >= framebuffers_.size()) throw std::runtime_error("Invalid FXAA output image index.");
    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = source_; barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = 1; barrier.subresourceRange.layerCount = 1;
    if (aoPass_ || !ambientOcclusion_)
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &barrier);
    // The level pass starts every frame from UNDEFINED, so restore a readable-to-renderable layout
    // transition after sampling. Its render pass discards prior contents and initializes the target.
    VkClearValue unused{};
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    begin.renderPass = pass_; begin.framebuffer = framebuffers_[imageIndex];
    begin.renderArea = {{0, 0}, extent_}; begin.clearValueCount = 1; begin.pClearValues = &unused;
    vkCmdBeginRenderPass(command, &begin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
    vkCmdBindDescriptorSets(command, VK_PIPELINE_BIND_POINT_GRAPHICS, layout_, 0, 1, &descriptorSet_, 0, nullptr);
    const float parameters[4]{1.0f / sourceExtent_.width, 1.0f / sourceExtent_.height,
        aoPass_?2.0f:(fxaa_?1.0f:0.0f),ambientOcclusion_?1.0f:0.0f};
    vkCmdPushConstants(command, layout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(parameters), parameters);
    vkCmdDraw(command, 3, 1, 0, 0);
    vkCmdEndRenderPass(command);
    barrier.srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    barrier.oldLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    if (!aoPass_)
        vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                             0, 0, nullptr, 0, nullptr, 1, &barrier);
}

} // namespace magebros::vulkan
