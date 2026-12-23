#include "vulkan_model_pipeline.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace magebros::vulkan {
namespace {

void Check(VkResult result, const char* action) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(action) + " failed (Vulkan " +
                                 std::to_string(static_cast<int>(result)) + ")");
}

std::uint32_t MemoryType(VkPhysicalDevice physical, std::uint32_t choices, VkMemoryPropertyFlags wanted) {
    VkPhysicalDeviceMemoryProperties properties{};
    vkGetPhysicalDeviceMemoryProperties(physical, &properties);
    for (std::uint32_t i = 0; i < properties.memoryTypeCount; ++i)
        if ((choices & (1u << i)) && (properties.memoryTypes[i].propertyFlags & wanted) == wanted)
            return i;
    throw std::runtime_error("No suitable Vulkan memory type is available for the model.");
}

void UploadBuffer(VkPhysicalDevice physical, VkDevice device, const void* data, VkDeviceSize size,
                  VkBufferUsageFlags usage, VkBuffer& buffer, VkDeviceMemory& memory) {
    if (!data || !size) throw std::runtime_error("Empty model buffer.");
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    info.size = size;
    info.usage = usage;
    info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    Check(vkCreateBuffer(device, &info, nullptr, &buffer), "Create model buffer");
    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(device, buffer, &requirements);
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    alloc.allocationSize = requirements.size;
    alloc.memoryTypeIndex = MemoryType(physical, requirements.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    Check(vkAllocateMemory(device, &alloc, nullptr, &memory), "Allocate model buffer");
    Check(vkBindBufferMemory(device, buffer, memory, 0), "Bind model buffer");
    void* mapped = nullptr;
    Check(vkMapMemory(device, memory, 0, size, 0, &mapped), "Map model buffer");
    std::memcpy(mapped, data, static_cast<std::size_t>(size));
    vkUnmapMemory(device, memory);
}

VkImageView MakeView(VkDevice device, VkImage image, VkFormat format, VkImageAspectFlags aspect) {
    VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    info.image = image;
    info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    info.format = format;
    info.subresourceRange.aspectMask = aspect;
    info.subresourceRange.levelCount = 1;
    info.subresourceRange.layerCount = 1;
    VkImageView view = VK_NULL_HANDLE;
    Check(vkCreateImageView(device, &info, nullptr, &view), "Create model image view");
    return view;
}

VkShaderModule MakeShader(VkDevice device, const std::vector<std::uint32_t>& words) {
    if (words.empty() || words[0] != 0x07230203u)
        throw std::runtime_error("Invalid or missing SPIR-V shader.");
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = words.size() * sizeof(words[0]);
    info.pCode = words.data();
    VkShaderModule module = VK_NULL_HANDLE;
    Check(vkCreateShaderModule(device, &info, nullptr, &module), "Create model shader");
    return module;
}

} // namespace

ModelPipeline::ModelPipeline(VkPhysicalDevice physical, VkDevice device, VkFormat colorFormat,
                             VkExtent2D extent, const std::vector<VkImage>& images,
                             const std::vector<std::uint32_t>& vertexShader,
                             const std::vector<std::uint32_t>& fragmentShader,
                             const RenderModel& model)
    : device_(device), extent_(extent) {
    try { Create(physical, colorFormat, images, vertexShader, fragmentShader, model); }
    catch (...) { Destroy(); throw; }
}

ModelPipeline::~ModelPipeline() { Destroy(); }

void ModelPipeline::Destroy() noexcept {
    if (!device_) return;
    if (vertexBuffer_) vkDestroyBuffer(device_, vertexBuffer_, nullptr);
    if (vertexMemory_) vkFreeMemory(device_, vertexMemory_, nullptr);
    if (indexBuffer_) vkDestroyBuffer(device_, indexBuffer_, nullptr);
    if (indexMemory_) vkFreeMemory(device_, indexMemory_, nullptr);
    for (auto framebuffer : framebuffers_) if (framebuffer) vkDestroyFramebuffer(device_, framebuffer, nullptr);
    if (pipeline_) vkDestroyPipeline(device_, pipeline_, nullptr);
    if (pipelineLayout_) vkDestroyPipelineLayout(device_, pipelineLayout_, nullptr);
    if (vertexModule_) vkDestroyShaderModule(device_, vertexModule_, nullptr);
    if (fragmentModule_) vkDestroyShaderModule(device_, fragmentModule_, nullptr);
    if (pass_) vkDestroyRenderPass(device_, pass_, nullptr);
    if (depthView_) vkDestroyImageView(device_, depthView_, nullptr);
    if (depthImage_) vkDestroyImage(device_, depthImage_, nullptr);
    if (depthMemory_) vkFreeMemory(device_, depthMemory_, nullptr);
    for (auto view : colorViews_) if (view) vkDestroyImageView(device_, view, nullptr);
    device_ = VK_NULL_HANDLE;
}

void ModelPipeline::Create(VkPhysicalDevice physical, VkFormat colorFormat,
                           const std::vector<VkImage>& images,
                           const std::vector<std::uint32_t>& vertexShader,
                           const std::vector<std::uint32_t>& fragmentShader,
                           const RenderModel& model) {
    static_assert(std::is_standard_layout<ModelVertex>::value, "vertex offsets must be defined");
    if (images.empty() || !extent_.width || !extent_.height || model.vertices.empty() ||
        model.indices.empty() || model.indices.size() > (std::numeric_limits<std::uint32_t>::max)())
        throw std::runtime_error("Invalid model or Vulkan surface.");
    for (auto index : model.indices) if (index >= model.vertices.size())
        throw std::runtime_error("Invalid model vertex index.");
    indexCount_ = static_cast<std::uint32_t>(model.indices.size());
    std::array<float, 3> low = model.vertices[0].position, high = low;
    for (const auto& vertex : model.vertices) for (int c = 0; c < 3; ++c) {
        low[c] = (std::min)(low[c], vertex.position[c]);
        high[c] = (std::max)(high[c], vertex.position[c]);
    }
    for (int c = 0; c < 3; ++c) center_[c] = (low[c] + high[c]) * 0.5f;
    radius_ = 0.01f;
    for (const auto& vertex : model.vertices) {
        float d = 0.0f;
        for (int c = 0; c < 3; ++c) { float v = vertex.position[c] - center_[c]; d += v * v; }
        radius_ = (std::max)(radius_, std::sqrt(d));
    }
    radius_ *= 1.15f;

    const VkFormat candidates[] = {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_D16_UNORM};
    for (auto candidate : candidates) {
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(physical, candidate, &props);
        if (props.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
            depthFormat_ = candidate; break;
        }
    }
    if (depthFormat_ == VK_FORMAT_UNDEFINED) throw std::runtime_error("No supported depth buffer format.");
    colorViews_.reserve(images.size());
    for (auto image : images) colorViews_.push_back(MakeView(device_, image, colorFormat, VK_IMAGE_ASPECT_COLOR_BIT));
    VkImageCreateInfo depth{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    depth.imageType = VK_IMAGE_TYPE_2D;
    depth.format = depthFormat_;
    depth.extent = {extent_.width, extent_.height, 1};
    depth.mipLevels = 1; depth.arrayLayers = 1;
    depth.samples = VK_SAMPLE_COUNT_1_BIT;
    depth.tiling = VK_IMAGE_TILING_OPTIMAL;
    depth.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    depth.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    depth.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    Check(vkCreateImage(device_, &depth, nullptr, &depthImage_), "Create depth image");
    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(device_, depthImage_, &requirements);
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    alloc.allocationSize = requirements.size;
    try {
        alloc.memoryTypeIndex = MemoryType(physical, requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    } catch (const std::runtime_error&) {
        alloc.memoryTypeIndex = MemoryType(physical, requirements.memoryTypeBits, 0);
    }
    Check(vkAllocateMemory(device_, &alloc, nullptr, &depthMemory_), "Allocate depth image");
    Check(vkBindImageMemory(device_, depthImage_, depthMemory_, 0), "Bind depth image");
    depthView_ = MakeView(device_, depthImage_, depthFormat_, VK_IMAGE_ASPECT_DEPTH_BIT);

    VkAttachmentDescription attachments[2]{};
    attachments[0].format = colorFormat;
    attachments[0].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[0].initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    attachments[0].finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    attachments[1].format = depthFormat_;
    attachments[1].samples = VK_SAMPLE_COUNT_1_BIT;
    attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depthRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1; subpass.pColorAttachments = &colorRef;
    subpass.pDepthStencilAttachment = &depthRef;
    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstStageMask = dependency.srcStageMask;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                               VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    VkRenderPassCreateInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    pass.attachmentCount = 2; pass.pAttachments = attachments;
    pass.subpassCount = 1; pass.pSubpasses = &subpass;
    pass.dependencyCount = 1; pass.pDependencies = &dependency;
    Check(vkCreateRenderPass(device_, &pass, nullptr, &pass_), "Create model render pass");
    framebuffers_.reserve(colorViews_.size());
    for (auto view : colorViews_) {
        VkImageView views[] = {view, depthView_};
        VkFramebufferCreateInfo framebuffer{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        framebuffer.renderPass = pass_; framebuffer.attachmentCount = 2; framebuffer.pAttachments = views;
        framebuffer.width = extent_.width; framebuffer.height = extent_.height; framebuffer.layers = 1;
        VkFramebuffer next = VK_NULL_HANDLE;
        Check(vkCreateFramebuffer(device_, &framebuffer, nullptr, &next), "Create model framebuffer");
        framebuffers_.push_back(next);
    }

    vertexModule_ = MakeShader(device_, vertexShader);
    fragmentModule_ = MakeShader(device_, fragmentShader);
    VkPushConstantRange range{};
    range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    range.size = 32 * sizeof(float);
    VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout.pushConstantRangeCount = 1; layout.pPushConstantRanges = &range;
    Check(vkCreatePipelineLayout(device_, &layout, nullptr, &pipelineLayout_), "Create model pipeline layout");
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = vertexModule_; stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fragmentModule_; stages[1].pName = "main";
    VkVertexInputBindingDescription binding{0, sizeof(ModelVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attributes[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(ModelVertex, position))},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(ModelVertex, normal))},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<std::uint32_t>(offsetof(ModelVertex, diffuse))},
        {3, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<std::uint32_t>(offsetof(ModelVertex, emissive))}
    };
    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInput.vertexBindingDescriptionCount = 1; vertexInput.pVertexBindingDescriptions = &binding;
    vertexInput.vertexAttributeDescriptionCount = 4; vertexInput.pVertexAttributeDescriptions = attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport viewport{0, 0, static_cast<float>(extent_.width), static_cast<float>(extent_.height), 0, 1};
    VkRect2D scissor{{0, 0}, extent_};
    VkPipelineViewportStateCreateInfo viewportInfo{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportInfo.viewportCount = 1; viewportInfo.pViewports = &viewport;
    viewportInfo.scissorCount = 1; viewportInfo.pScissors = &scissor;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode = VK_POLYGON_MODE_FILL; raster.cullMode = VK_CULL_MODE_NONE;
    raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; raster.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depthState{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depthState.depthTestEnable = VK_TRUE; depthState.depthWriteEnable = VK_TRUE;
    depthState.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState blend{};
    blend.blendEnable = VK_TRUE; blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; blend.colorBlendOp = VK_BLEND_OP_ADD;
    blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend.alphaBlendOp = VK_BLEND_OP_ADD;
    blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendStateCreateInfo blendState{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blendState.attachmentCount = 1; blendState.pAttachments = &blend;
    VkGraphicsPipelineCreateInfo pipeline{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipeline.stageCount = 2; pipeline.pStages = stages; pipeline.pVertexInputState = &vertexInput;
    pipeline.pInputAssemblyState = &assembly; pipeline.pViewportState = &viewportInfo;
    pipeline.pRasterizationState = &raster; pipeline.pMultisampleState = &multisample;
    pipeline.pDepthStencilState = &depthState; pipeline.pColorBlendState = &blendState;
    pipeline.layout = pipelineLayout_; pipeline.renderPass = pass_; pipeline.subpass = 0;
    Check(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pipeline, nullptr, &pipeline_), "Create model graphics pipeline");
    UploadBuffer(physical, device_, model.vertices.data(), model.vertices.size() * sizeof(ModelVertex),
                 VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vertexBuffer_, vertexMemory_);
    UploadBuffer(physical, device_, model.indices.data(), model.indices.size() * sizeof(std::uint32_t),
                 VK_BUFFER_USAGE_INDEX_BUFFER_BIT, indexBuffer_, indexMemory_);
}

void ModelPipeline::Record(VkCommandBuffer command, std::uint32_t image, float angle) const {
    if (image >= framebuffers_.size()) throw std::runtime_error("Invalid model framebuffer index.");
    VkClearValue clear[2]{};
    clear[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    begin.renderPass = pass_; begin.framebuffer = framebuffers_[image];
    begin.renderArea.extent = extent_; begin.clearValueCount = 2; begin.pClearValues = clear;
    vkCmdBeginRenderPass(command, &begin, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(command, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
    const VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(command, 0, 1, &vertexBuffer_, &offset);
    vkCmdBindIndexBuffer(command, indexBuffer_, 0, VK_INDEX_TYPE_UINT32);
    const float c = std::cos(angle), s = std::sin(angle);
    const float elevationCos = 0.8660254f, elevationSin = 0.5f;
    const float aspect = static_cast<float>(extent_.width) / static_cast<float>(extent_.height);
    const float sx = 1.0f / (radius_ * (std::max)(1.0f, aspect));
    const float sy = 1.0f / (radius_ * (std::max)(1.0f, 1.0f / aspect));
    const float sz = 0.24f / radius_;
    // Column-major matrices: center the model, rotate about its vertical Z axis,
    // and use an orthographic camera with a 30-degree elevation.
    float pc[32]{};
    pc[0] = sx*c; pc[4] = -sx*s;
    pc[1] = sy*elevationSin*s; pc[5] = sy*elevationSin*c; pc[9] = -sy*elevationCos;
    pc[2] = sz*elevationCos*s; pc[6] = sz*elevationCos*c; pc[10] = sz*elevationSin;
    pc[12] = -(pc[0]*center_[0] + pc[4]*center_[1]);
    pc[13] = -(pc[1]*center_[0] + pc[5]*center_[1] + pc[9]*center_[2]);
    pc[14] = 0.5f - (pc[2]*center_[0] + pc[6]*center_[1] + pc[10]*center_[2]);
    pc[15] = 1.0f;
    pc[16] = c; pc[20] = -s; pc[17] = s; pc[21] = c; pc[26] = 1.0f; pc[31] = 1.0f;
    vkCmdPushConstants(command, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(pc), pc);
    vkCmdDrawIndexed(command, indexCount_, 1, 0, 0, 0);
    vkCmdEndRenderPass(command);
}

} // namespace magebros::vulkan
