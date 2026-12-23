#include "level_pipeline.hpp"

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
void Check(VkResult result,const char* action){
    if(result!=VK_SUCCESS)throw std::runtime_error(std::string(action)+" failed (Vulkan "+std::to_string(static_cast<int>(result))+")");
}
std::uint32_t MemoryType(VkPhysicalDevice physical,std::uint32_t choices,VkMemoryPropertyFlags flags){
    VkPhysicalDeviceMemoryProperties properties{};vkGetPhysicalDeviceMemoryProperties(physical,&properties);
    for(std::uint32_t i=0;i<properties.memoryTypeCount;i++)
        if((choices&(1u<<i))&&(properties.memoryTypes[i].propertyFlags&flags)==flags)return i;
    throw std::runtime_error("No suitable Vulkan memory type for the level.");
}
std::uint32_t PreferDeviceMemory(VkPhysicalDevice physical,std::uint32_t choices){
    try{return MemoryType(physical,choices,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);}
    catch(const std::runtime_error&){return MemoryType(physical,choices,0);}
}
std::array<float,16> ActorMatrix(const std::array<float,16>& view,const SceneDraw& draw){
    const float sx=draw.scale*draw.scaleX,syScale=draw.scale*draw.scaleY,sz=draw.scale*draw.scaleZ;
    if (draw.yaw == 0.0f && draw.pitch == 0.0f && draw.roll == 0.0f) {
        auto result = view;
        for (int row = 0; row < 4; ++row) {
            result[row] *= sx;
            result[4 + row] *= syScale;
            result[8 + row] *= sz;
            result[12 + row] += view[row] * draw.position[0] + view[4 + row] * draw.position[1] +
                                view[8 + row] * draw.position[2];
        }
        return result;
    }
    const float cy=std::cos(draw.yaw),sy=std::sin(draw.yaw),cp=std::cos(draw.pitch),sp=std::sin(draw.pitch),cr=std::cos(draw.roll),sr=std::sin(draw.roll);
    const std::array<float,16> model{{sx*(cy*cr+sy*sp*sr),sx*cp*sr,sx*(-sy*cr+cy*sp*sr),0,
                                      syScale*(-cy*sr+sy*sp*cr),syScale*cp*cr,syScale*(sy*sr+cy*sp*cr),0,
                                      sz*sy*cp,-sz*sp,sz*cy*cp,0,
                                      draw.position[0],draw.position[1],draw.position[2],1}};
    std::array<float,16> result{};
    for(int c=0;c<4;++c)for(int r=0;r<4;++r)for(int k=0;k<4;++k)result[c*4+r]+=view[k*4+r]*model[c*4+k];
    return result;
}
// The inverse of the frame's camera matrix recovers world positions at the
// vertices, before rasterization. Unlike screen-depth reconstruction, this
// stays on the current triangle at silhouettes and shared edges.
std::array<float,16> InverseMatrix(const std::array<float,16>& matrix){
    double rows[4][8]{};
    for(int r=0;r<4;++r){for(int c=0;c<4;++c)rows[r][c]=matrix[c*4+r];rows[r][r+4]=1;}
    for(int c=0;c<4;++c){
        int pivot=c;for(int r=c+1;r<4;++r)if(std::abs(rows[r][c])>std::abs(rows[pivot][c]))pivot=r;
        if(std::abs(rows[pivot][c])<1e-14)throw std::runtime_error("Singular camera matrix for geometry shadows.");
        for(int k=0;k<8;++k)std::swap(rows[c][k],rows[pivot][k]);
        const double divisor=rows[c][c];for(double& value:rows[c])value/=divisor;
        for(int r=0;r<4;++r)if(r!=c){const double factor=rows[r][c];for(int k=0;k<8;++k)rows[r][k]-=rows[c][k]*factor;}
    }
    std::array<float,16> inverse{};
    for(int r=0;r<4;++r)for(int c=0;c<4;++c)inverse[c*4+r]=static_cast<float>(rows[r][c+4]);
    return inverse;
}
struct Push {
    std::array<float,16> matrix;
    std::array<float,4> style;
    std::array<float,4> waterRegion;
    std::array<float,4> waterScroll;
    std::array<float,4> shadowStyle; // Receives shadows, inverse actor scales.
};
static_assert(sizeof(Push)==128,"Push constants must match the level vertex shader");
void Buffer(VkPhysicalDevice physical,VkDevice device,const void* data,VkDeviceSize size,
            VkBufferUsageFlags usage,VkBuffer& buffer,VkDeviceMemory& memory){
    if(!data||!size)throw std::runtime_error("Empty level buffer.");
    VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};info.size=size;info.usage=usage;info.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
    Check(vkCreateBuffer(device,&info,nullptr,&buffer),"Create level buffer");
    VkMemoryRequirements requirements{};vkGetBufferMemoryRequirements(device,buffer,&requirements);
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};alloc.allocationSize=requirements.size;
    alloc.memoryTypeIndex=MemoryType(physical,requirements.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    Check(vkAllocateMemory(device,&alloc,nullptr,&memory),"Allocate level buffer");
    Check(vkBindBufferMemory(device,buffer,memory,0),"Bind level buffer");
    void* mapped=nullptr;Check(vkMapMemory(device,memory,0,size,0,&mapped),"Map level buffer");
    std::memcpy(mapped,data,static_cast<std::size_t>(size));vkUnmapMemory(device,memory);
}
void Image(VkPhysicalDevice physical,VkDevice device,VkFormat format,std::uint32_t width,std::uint32_t height,
           VkImageUsageFlags usage,VkImage& image,VkDeviceMemory& memory){
    VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};info.imageType=VK_IMAGE_TYPE_2D;
    info.format=format;info.extent={width,height,1};info.mipLevels=1;info.arrayLayers=1;
    info.samples=VK_SAMPLE_COUNT_1_BIT;info.tiling=VK_IMAGE_TILING_OPTIMAL;info.usage=usage;
    info.sharingMode=VK_SHARING_MODE_EXCLUSIVE;info.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
    Check(vkCreateImage(device,&info,nullptr,&image),"Create level image");
    VkMemoryRequirements requirements{};vkGetImageMemoryRequirements(device,image,&requirements);
    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};alloc.allocationSize=requirements.size;
    alloc.memoryTypeIndex=PreferDeviceMemory(physical,requirements.memoryTypeBits);
    Check(vkAllocateMemory(device,&alloc,nullptr,&memory),"Allocate level image");
    Check(vkBindImageMemory(device,image,memory,0),"Bind level image");
}
VkImageView View(VkDevice device,VkImage image,VkFormat format,VkImageAspectFlags aspect){
    VkImageViewCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};info.image=image;info.viewType=VK_IMAGE_VIEW_TYPE_2D;
    info.format=format;info.subresourceRange.aspectMask=aspect;info.subresourceRange.levelCount=1;info.subresourceRange.layerCount=1;
    VkImageView view=VK_NULL_HANDLE;Check(vkCreateImageView(device,&info,nullptr,&view),"Create level image view");return view;
}
VkShaderModule Shader(VkDevice device,const std::vector<std::uint32_t>& code){
    if(code.empty()||code[0]!=0x07230203u)throw std::runtime_error("Invalid or missing level shader.");
    VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};info.codeSize=code.size()*sizeof(code[0]);info.pCode=code.data();
    VkShaderModule shader=VK_NULL_HANDLE;Check(vkCreateShaderModule(device,&info,nullptr,&shader),"Create level shader");return shader;
}
void UploadTexture(VkPhysicalDevice physical,VkDevice device,VkQueue queue,VkCommandPool pool,
                   VkImage image,const SceneData& scene){
    VkBuffer staging=VK_NULL_HANDLE;VkDeviceMemory memory=VK_NULL_HANDLE;VkCommandBuffer command=VK_NULL_HANDLE;
    bool submitted=false;
    try{
        Buffer(physical,device,scene.rgba.data(),scene.rgba.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,staging,memory);
        VkCommandBufferAllocateInfo alloc{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};alloc.commandPool=pool;
        alloc.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;alloc.commandBufferCount=1;
        Check(vkAllocateCommandBuffers(device,&alloc,&command),"Allocate texture transfer command");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        Check(vkBeginCommandBuffer(command,&begin),"Begin texture transfer");
        VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};barrier.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;barrier.image=image;
        barrier.subresourceRange.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;barrier.subresourceRange.levelCount=1;barrier.subresourceRange.layerCount=1;
        barrier.dstAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
        VkBufferImageCopy copy{};copy.imageSubresource.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;copy.imageSubresource.layerCount=1;
        copy.imageExtent={scene.textureWidth,scene.textureHeight,1};
        vkCmdCopyBufferToImage(command,staging,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        barrier.oldLayout=VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;barrier.newLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;barrier.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        vkCmdPipelineBarrier(command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,0,0,nullptr,0,nullptr,1,&barrier);
        Check(vkEndCommandBuffer(command),"End texture transfer");
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&command;
        Check(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE),"Submit texture transfer");submitted=true;
        Check(vkQueueWaitIdle(queue),"Wait for texture transfer");submitted=false;
    }catch(...){
        if(submitted)(void)vkDeviceWaitIdle(device);
        if(command)vkFreeCommandBuffers(device,pool,1,&command);
        if(staging)vkDestroyBuffer(device,staging,nullptr);if(memory)vkFreeMemory(device,memory,nullptr);
        throw;
    }
    if(command)vkFreeCommandBuffers(device,pool,1,&command);
    if(staging)vkDestroyBuffer(device,staging,nullptr);if(memory)vkFreeMemory(device,memory,nullptr);
}
} // namespace

LevelPipeline::LevelPipeline(VkPhysicalDevice physical,VkDevice device,VkQueue queue,VkCommandPool pool,
                             VkFormat format,VkExtent2D extent,PixelSize output,const std::vector<VkImage>& images,
                             const std::vector<std::uint32_t>& vertex,const std::vector<std::uint32_t>& fragment,
                             const SceneData& scene,bool offscreen,bool excludeHud,bool overlayOnly,bool sampleDepth,bool shadowOnly,VkImageView shadowView,float textureAnisotropy):device_(device),extent_(extent),fitMenuViewport_(scene.fitMenuViewport),excludeHud_(excludeHud),overlayOnly_(overlayOnly),sampleDepth_(sampleDepth),shadowOnly_(shadowOnly),textureAnisotropy_(textureAnisotropy),shadowView_(shadowView){
    try{Create(physical,queue,pool,format,output,images,vertex,fragment,scene,offscreen);}catch(...){Destroy();throw;}
}
LevelPipeline::~LevelPipeline(){Destroy();}
void LevelPipeline::Destroy() noexcept{
    if(!device_)return;
    if(vertexBuffer_)vkDestroyBuffer(device_,vertexBuffer_,nullptr);if(vertexMemory_)vkFreeMemory(device_,vertexMemory_,nullptr);
    if(indexBuffer_)vkDestroyBuffer(device_,indexBuffer_,nullptr);if(indexMemory_)vkFreeMemory(device_,indexMemory_,nullptr);
    for(auto f:framebuffers_)if(f)vkDestroyFramebuffer(device_,f,nullptr);
    if(opaquePipeline_)vkDestroyPipeline(device_,opaquePipeline_,nullptr);
    if(alphaPipeline_)vkDestroyPipeline(device_,alphaPipeline_,nullptr);
    if(particlePipeline_)vkDestroyPipeline(device_,particlePipeline_,nullptr);
    if(shadowPipeline_)vkDestroyPipeline(device_,shadowPipeline_,nullptr);
    if(hudPipeline_)vkDestroyPipeline(device_,hudPipeline_,nullptr);
    if(layout_)vkDestroyPipelineLayout(device_,layout_,nullptr);
    if(vertexShader_)vkDestroyShaderModule(device_,vertexShader_,nullptr);if(fragmentShader_)vkDestroyShaderModule(device_,fragmentShader_,nullptr);
    if(pass_)vkDestroyRenderPass(device_,pass_,nullptr);
    if(shadowData_)vkUnmapMemory(device_,shadowMemory_);
    if(shadowBuffer_)vkDestroyBuffer(device_,shadowBuffer_,nullptr);
    if(shadowMemory_)vkFreeMemory(device_,shadowMemory_,nullptr);
    if(descriptorPool_)vkDestroyDescriptorPool(device_,descriptorPool_,nullptr);
    if(descriptorLayout_)vkDestroyDescriptorSetLayout(device_,descriptorLayout_,nullptr);
    if(sampler_)vkDestroySampler(device_,sampler_,nullptr);
    if(shadowSampler_)vkDestroySampler(device_,shadowSampler_,nullptr);
    if(textureView_)vkDestroyImageView(device_,textureView_,nullptr);
    if(textureImage_)vkDestroyImage(device_,textureImage_,nullptr);if(textureMemory_)vkFreeMemory(device_,textureMemory_,nullptr);
    if(normalView_)vkDestroyImageView(device_,normalView_,nullptr);
    if(normalImage_)vkDestroyImage(device_,normalImage_,nullptr);
    if(normalMemory_)vkFreeMemory(device_,normalMemory_,nullptr);
    if(depthView_)vkDestroyImageView(device_,depthView_,nullptr);
    if(depthImage_)vkDestroyImage(device_,depthImage_,nullptr);if(depthMemory_)vkFreeMemory(device_,depthMemory_,nullptr);
    for(auto v:colorViews_)if(v)vkDestroyImageView(device_,v,nullptr);
    device_=VK_NULL_HANDLE;
}
void LevelPipeline::Create(VkPhysicalDevice physical,VkQueue queue,VkCommandPool pool,VkFormat colorFormat,
                           PixelSize output,const std::vector<VkImage>& images,const std::vector<std::uint32_t>& vertex,
                           const std::vector<std::uint32_t>& fragment,const SceneData& scene,bool offscreen){
    static_assert(std::is_standard_layout<SceneVertex>::value,"Vertex offsets must be defined.");
    if(images.empty()||!extent_.width||!extent_.height||!output.width||!output.height||
       scene.vertices.empty()||scene.indices.empty()||
       !scene.textureWidth||!scene.textureHeight||
       static_cast<std::uint64_t>(scene.textureWidth)*scene.textureHeight*4!=scene.rgba.size()||
       static_cast<std::uint64_t>(scene.opaqueIndexCount)+scene.dynamicIndexCount+scene.scrollIndexCount!=scene.indices.size())
        throw std::runtime_error("Invalid Vulkan level scene.");
    for(auto i:scene.indices)if(i>=scene.vertices.size())throw std::runtime_error("Invalid level scene index.");
    opaqueCount_=scene.opaqueIndexCount;
    scrollLayers_=scene.scrollLayers;
    const auto dynamicEnd=static_cast<std::uint64_t>(opaqueCount_)+scene.dynamicIndexCount;
    dynamicMeshes_.reserve(scene.dynamicMeshes.size());
    for(const auto& mesh:scene.dynamicMeshes) {
        if(mesh.firstIndex<opaqueCount_ || static_cast<std::uint64_t>(mesh.firstIndex)+mesh.indexCount>dynamicEnd)
            throw std::runtime_error("Invalid dynamic model index range.");
        if (!dynamicMeshes_.emplace(mesh.resource, mesh).second)
            throw std::runtime_error("Duplicate dynamic model resource "+std::to_string(mesh.resource));
    }
    std::uint64_t scrollLayerIndexCount=0;
    for(const auto& layer:scrollLayers_){
        if(layer.firstIndex<dynamicEnd||
           static_cast<std::uint64_t>(layer.firstIndex)+layer.indexCount>scene.indices.size())
            throw std::runtime_error("Invalid scrolling texture index range.");
        scrollLayerIndexCount+=layer.indexCount;
    }
    if(scrollLayerIndexCount!=scene.scrollIndexCount)throw std::runtime_error("Scrolling texture ranges do not match the scene.");
    VkFormat depthFormat=VK_FORMAT_UNDEFINED;
    for(auto f:{VK_FORMAT_D32_SFLOAT,VK_FORMAT_D24_UNORM_S8_UINT,VK_FORMAT_D16_UNORM}){
        VkFormatProperties p{};vkGetPhysicalDeviceFormatProperties(physical,f,&p);
        if((p.optimalTilingFeatures&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)&&
           (!sampleDepth_||(p.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT))){depthFormat=f;break;}
    }
    if(depthFormat==VK_FORMAT_UNDEFINED)throw std::runtime_error("No supported level depth buffer format.");
    VkFormatProperties textureProperties{};vkGetPhysicalDeviceFormatProperties(physical,VK_FORMAT_R8G8B8A8_UNORM,&textureProperties);
    if(!(textureProperties.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT))throw std::runtime_error("No suitable Vulkan texture format.");
    colorViews_.reserve(images.size());
    for(auto image:images)colorViews_.push_back(View(device_,image,colorFormat,VK_IMAGE_ASPECT_COLOR_BIT));
    Image(physical,device_,depthFormat,extent_.width,extent_.height,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|(sampleDepth_?VK_IMAGE_USAGE_SAMPLED_BIT:0),depthImage_,depthMemory_);
    depthView_=View(device_,depthImage_,depthFormat,VK_IMAGE_ASPECT_DEPTH_BIT);
    if(sampleDepth_&&!shadowOnly_){
        Image(physical,device_,VK_FORMAT_R16G16B16A16_SFLOAT,extent_.width,extent_.height,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,normalImage_,normalMemory_);
        normalView_=View(device_,normalImage_,VK_FORMAT_R16G16B16A16_SFLOAT,VK_IMAGE_ASPECT_COLOR_BIT);
    }
    Image(physical,device_,VK_FORMAT_R8G8B8A8_UNORM,scene.textureWidth,scene.textureHeight,
          VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,textureImage_,textureMemory_);
    UploadTexture(physical,device_,queue,pool,textureImage_,scene);
    textureView_=View(device_,textureImage_,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_ASPECT_COLOR_BIT);
    VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    const auto filter=(textureProperties.optimalTilingFeatures&VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)?VK_FILTER_LINEAR:VK_FILTER_NEAREST;
    sampler.magFilter=filter;sampler.minFilter=filter;sampler.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sampler.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;sampler.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sampler.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;sampler.maxAnisotropy=1.0f;sampler.minLod=0;sampler.maxLod=0;
    if(textureAnisotropy_>1.f&&filter==VK_FILTER_LINEAR&&!overlayOnly_&&!shadowOnly_){
        VkPhysicalDeviceProperties properties{};vkGetPhysicalDeviceProperties(physical,&properties);
        sampler.anisotropyEnable=VK_TRUE;
        sampler.maxAnisotropy=(std::min)(16.f,(std::min)(textureAnisotropy_,properties.limits.maxSamplerAnisotropy));
        // Allow minification while still selecting the atlas's only mip level.
        sampler.maxLod=.25f;
    }
    Check(vkCreateSampler(device_,&sampler,nullptr,&sampler_),"Create level sampler");
    sampler.magFilter=sampler.minFilter=VK_FILTER_NEAREST;
    sampler.anisotropyEnable=VK_FALSE;sampler.maxAnisotropy=1.f;sampler.maxLod=0;
    Check(vkCreateSampler(device_,&sampler,nullptr,&shadowSampler_),"Create geometry shadow sampler");
    GeometryShadowFrame empty{};
    Buffer(physical,device_,&empty,sizeof(empty),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,shadowBuffer_,shadowMemory_);
    Check(vkMapMemory(device_,shadowMemory_,0,sizeof(empty),0,&shadowData_),"Map geometry shadow frame");
    VkDescriptorSetLayoutBinding bindings[3]{
        {0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
        {2,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
    VkDescriptorSetLayoutCreateInfo setLayout{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};setLayout.bindingCount=3;setLayout.pBindings=bindings;
    Check(vkCreateDescriptorSetLayout(device_,&setLayout,nullptr,&descriptorLayout_),"Create level descriptor layout");
    VkDescriptorPoolSize poolSizes[2]{{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,2},{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1}};
    VkDescriptorPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};poolInfo.maxSets=1;poolInfo.poolSizeCount=2;poolInfo.pPoolSizes=poolSizes;
    Check(vkCreateDescriptorPool(device_,&poolInfo,nullptr,&descriptorPool_),"Create level descriptor pool");
    VkDescriptorSetAllocateInfo setAlloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};setAlloc.descriptorPool=descriptorPool_;
    setAlloc.descriptorSetCount=1;setAlloc.pSetLayouts=&descriptorLayout_;
    Check(vkAllocateDescriptorSets(device_,&setAlloc,&descriptorSet_),"Allocate level descriptor set");
    VkDescriptorImageInfo imageInfo{};imageInfo.sampler=sampler_;imageInfo.imageView=textureView_;imageInfo.imageLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=descriptorSet_;write.dstBinding=0;
    write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&imageInfo;
    vkUpdateDescriptorSets(device_,1,&write,0,nullptr);
    // An inert atlas binding keeps HUD/shadow-only passes valid without
    // sampling their own depth attachment (an illegal framebuffer feedback).
    VkDescriptorImageInfo shadowImage{shadowSampler_,shadowView_?shadowView_:textureView_,
        shadowView_?VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    write.dstBinding=1;write.pImageInfo=&shadowImage;vkUpdateDescriptorSets(device_,1,&write,0,nullptr);
    VkDescriptorBufferInfo shadowUniform{shadowBuffer_,0,sizeof(GeometryShadowFrame)};
    write.dstBinding=2;write.descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;write.pImageInfo=nullptr;write.pBufferInfo=&shadowUniform;
    vkUpdateDescriptorSets(device_,1,&write,0,nullptr);

    VkAttachmentDescription attachments[3]{};
    attachments[0].format=colorFormat;attachments[0].samples=VK_SAMPLE_COUNT_1_BIT;
    attachments[0].loadOp=overlayOnly_?VK_ATTACHMENT_LOAD_OP_LOAD:VK_ATTACHMENT_LOAD_OP_CLEAR;attachments[0].storeOp=VK_ATTACHMENT_STORE_OP_STORE;
    attachments[0].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachments[0].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[0].initialLayout=overlayOnly_?VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[0].finalLayout=offscreen?VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    attachments[1].format=depthFormat;attachments[1].samples=VK_SAMPLE_COUNT_1_BIT;
    attachments[1].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachments[1].storeOp=sampleDepth_?VK_ATTACHMENT_STORE_OP_STORE:VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachments[1].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
    attachments[1].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;attachments[1].finalLayout=sampleDepth_?VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    attachments[2]=attachments[0];attachments[2].format=VK_FORMAT_R16G16B16A16_SFLOAT;
    attachments[2].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachments[2].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
    attachments[2].finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    VkAttachmentReference colorRefs[2]{{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},{2,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}},depthRef{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};subpass.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;subpass.colorAttachmentCount=(sampleDepth_&&!shadowOnly_)?2:1;
    subpass.pColorAttachments=colorRefs;subpass.pDepthStencilAttachment=&depthRef;
    VkSubpassDependency dependencies[2]{};
    auto& begin = dependencies[0];
    begin.srcSubpass=VK_SUBPASS_EXTERNAL;begin.dstSubpass=0;
    begin.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    begin.dstStageMask=begin.srcStageMask;
    begin.srcAccessMask=overlayOnly_?VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT:0;
    begin.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    auto& end = dependencies[1];
    end.srcSubpass=0;end.dstSubpass=VK_SUBPASS_EXTERNAL;
    end.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    end.dstStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT|(sampleDepth_?VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT:0);
    end.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|(sampleDepth_?VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT:0);
    end.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT|(sampleDepth_?VK_ACCESS_SHADER_READ_BIT:0);
    VkRenderPassCreateInfo pass{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};pass.attachmentCount=(sampleDepth_&&!shadowOnly_)?3:2;pass.pAttachments=attachments;
    pass.subpassCount=1;pass.pSubpasses=&subpass;pass.dependencyCount=offscreen?2u:1u;pass.pDependencies=dependencies;
    Check(vkCreateRenderPass(device_,&pass,nullptr,&pass_),"Create level render pass");
    framebuffers_.reserve(colorViews_.size());
    for(auto view:colorViews_){
        VkImageView views[]={view,depthView_,normalView_};VkFramebufferCreateInfo f{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        f.renderPass=pass_;f.attachmentCount=(sampleDepth_&&!shadowOnly_)?3:2;f.pAttachments=views;f.width=extent_.width;f.height=extent_.height;f.layers=1;
        VkFramebuffer framebuffer=VK_NULL_HANDLE;Check(vkCreateFramebuffer(device_,&f,nullptr,&framebuffer),"Create level framebuffer");
        framebuffers_.push_back(framebuffer);
    }
    vertexShader_=Shader(device_,vertex);fragmentShader_=Shader(device_,fragment);
    VkPushConstantRange push{};push.stageFlags=VK_SHADER_STAGE_VERTEX_BIT;push.size=sizeof(Push);
    VkPipelineLayoutCreateInfo layout{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};layout.setLayoutCount=1;layout.pSetLayouts=&descriptorLayout_;
    layout.pushConstantRangeCount=1;layout.pPushConstantRanges=&push;
    Check(vkCreatePipelineLayout(device_,&layout,nullptr,&layout_),"Create level pipeline layout");
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=vertexShader_;stages[0].pName="main";
    stages[1].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=fragmentShader_;stages[1].pName="main";
    VkVertexInputBindingDescription vertexBinding{0,sizeof(SceneVertex),VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attributes[]={
        {0,0,VK_FORMAT_R32G32B32_SFLOAT,static_cast<std::uint32_t>(offsetof(SceneVertex,position))},
        {1,0,VK_FORMAT_R32G32_SFLOAT,static_cast<std::uint32_t>(offsetof(SceneVertex,uv))},
        {2,0,VK_FORMAT_R32G32B32A32_SFLOAT,static_cast<std::uint32_t>(offsetof(SceneVertex,color))},
        {3,0,VK_FORMAT_R32G32B32_SFLOAT,static_cast<std::uint32_t>(offsetof(SceneVertex,normal))},
        {4,0,VK_FORMAT_R32G32B32_SFLOAT,static_cast<std::uint32_t>(offsetof(SceneVertex,emissive))}};
    VkPipelineVertexInputStateCreateInfo vertexInput{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInput.vertexBindingDescriptionCount=1;vertexInput.pVertexBindingDescriptions=&vertexBinding;
    vertexInput.vertexAttributeDescriptionCount=5;vertexInput.pVertexAttributeDescriptions=attributes;
    VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport viewport{0,0,static_cast<float>(extent_.width),static_cast<float>(extent_.height),0,1};VkRect2D scissor{{0,0},extent_};
    if(fitMenuViewport_){
        // Map the 4:3 rectangle from the window into the render target. In
        // fullscreen they can have different sizes and aspect ratios.
        const auto fit=FitRectangle(kMenuSize,output);
        const auto x=[&](std::uint32_t edge){return static_cast<std::uint32_t>(std::uint64_t(edge)*extent_.width/output.width);};
        const auto y=[&](std::uint32_t edge){return static_cast<std::uint32_t>(std::uint64_t(edge)*extent_.height/output.height);};
        const auto left=x(fit.x),top=y(fit.y);
        const auto width=(std::max)(1u,x(fit.x+fit.size.width)-left);
        const auto height=(std::max)(1u,y(fit.y+fit.size.height)-top);
        scissor={{static_cast<std::int32_t>(left),static_cast<std::int32_t>(top)},{width,height}};
        viewport={static_cast<float>(left),static_cast<float>(top),static_cast<float>(width),static_cast<float>(height),0,1};
    }
    VkPipelineViewportStateCreateInfo viewportInfo{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};viewportInfo.viewportCount=1;
    viewportInfo.pViewports=&viewport;viewportInfo.scissorCount=1;viewportInfo.pScissors=&scissor;
    VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;raster.lineWidth=1;
    // A small slope-scaled caster offset plus receiver-plane correction in
    // the material shader avoids false self-shadowing without a normal offset.
    raster.depthBiasEnable=shadowOnly_?VK_TRUE:VK_FALSE;
    raster.depthBiasConstantFactor=1.0f;raster.depthBiasSlopeFactor=1.5f;
    VkPipelineMultisampleStateCreateInfo multisample{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};multisample.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};depth.depthTestEnable=VK_TRUE;
    depth.depthWriteEnable=VK_TRUE;depth.depthCompareOp=VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState blend{};blend.blendEnable=VK_TRUE;blend.srcColorBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;
    blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;blend.colorBlendOp=VK_BLEND_OP_ADD;
    blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;blend.alphaBlendOp=VK_BLEND_OP_ADD;
    blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
    VkPipelineColorBlendAttachmentState blendStates[2]{};
    VkPipelineColorBlendStateCreateInfo blendInfo{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};blendInfo.attachmentCount=(sampleDepth_&&!shadowOnly_)?2:1;blendInfo.pAttachments=blendStates;
    VkGraphicsPipelineCreateInfo pipeline{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};pipeline.stageCount=2;pipeline.pStages=stages;
    pipeline.pVertexInputState=&vertexInput;pipeline.pInputAssemblyState=&assembly;pipeline.pViewportState=&viewportInfo;
    pipeline.pRasterizationState=&raster;pipeline.pMultisampleState=&multisample;pipeline.pDepthStencilState=&depth;pipeline.pColorBlendState=&blendInfo;
    pipeline.layout=layout_;pipeline.renderPass=pass_;pipeline.subpass=0;
    blendStates[0]=blendStates[1]=blend;
        Check(vkCreateGraphicsPipelines(device_,VK_NULL_HANDLE,1,&pipeline,nullptr,&opaquePipeline_),"Create level graphics pipeline");
    if(std::any_of(scrollLayers_.begin(),scrollLayers_.end(),[](const auto& layer){return layer.blend!=LayerBlend::Opaque;})){
        depth.depthWriteEnable=VK_FALSE;
        blendStates[0]=blendStates[1]=blend;
        Check(vkCreateGraphicsPipelines(device_,VK_NULL_HANDLE,1,&pipeline,nullptr,&alphaPipeline_),"Create translucent layer pipeline");
    }
    if(std::any_of(scene.dynamicMeshes.begin(),scene.dynamicMeshes.end(),[](const auto& mesh){return mesh.particle;})){
        depth.depthWriteEnable=VK_FALSE;blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE;
        blendStates[0]=blendStates[1]=blend;
        Check(vkCreateGraphicsPipelines(device_,VK_NULL_HANDLE,1,&pipeline,nullptr,&particlePipeline_),"Create particle graphics pipeline");
    }
    if(dynamicMeshes_.find(static_cast<std::uint16_t>(0x8000u|(0x0a3u<<4)))!=dynamicMeshes_.end()){
        depth.depthWriteEnable=VK_FALSE;blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendStates[0]=blendStates[1]=blend;
        Check(vkCreateGraphicsPipelines(device_,VK_NULL_HANDLE,1,&pipeline,nullptr,&shadowPipeline_),"Create projected shadow graphics pipeline");
    }
    if(std::any_of(scene.dynamicMeshes.begin(),scene.dynamicMeshes.end(),[](const auto& mesh){return mesh.screenSpace;})){
        depth.depthTestEnable=VK_FALSE;depth.depthWriteEnable=VK_FALSE;
        blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendStates[0]=blendStates[1]=blend;
        Check(vkCreateGraphicsPipelines(device_,VK_NULL_HANDLE,1,&pipeline,nullptr,&hudPipeline_),"Create HUD graphics pipeline");
    }
    Buffer(physical,device_,scene.vertices.data(),scene.vertices.size()*sizeof(SceneVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,vertexBuffer_,vertexMemory_);
    Buffer(physical,device_,scene.indices.data(),scene.indices.size()*sizeof(std::uint32_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,indexBuffer_,indexMemory_);
}
void LevelPipeline::Record(VkCommandBuffer command,std::uint32_t image,const std::array<float,16>& matrix,
                          const std::vector<SceneDraw>& actors,PixelSize output,std::uint32_t clearColor,
                          double animationTicks,const GeometryShadowFrame& shadows) const{
    if(image>=framebuffers_.size())throw std::runtime_error("Invalid level framebuffer index.");
    auto frame=shadows;
    if(shadowOnly_||overlayOnly_||fitMenuViewport_)frame.parameters[0]=0;
    if(frame.parameters[0]>.5f){
        if(!shadowView_)throw std::runtime_error("Geometry shadow map is unavailable.");
        frame.worldFromClip=InverseMatrix(matrix);
        const float w=frame.worldFromClip[11];
        if(std::abs(w)>1e-8f)for(int i=0;i<3;++i)frame.eyePosition[i]=frame.worldFromClip[8+i]/w;
        const float lightScale=std::sqrt(frame.lightMatrix[0]*frame.lightMatrix[0]+frame.lightMatrix[4]*frame.lightMatrix[4]+frame.lightMatrix[8]*frame.lightMatrix[8]);
        frame.eyePosition[3]=lightScale>1e-8f?2.f*frame.parameters[1]/lightScale:0.f;
    }
    std::memcpy(shadowData_,&frame,sizeof(frame));
    VkClearValue clear[3]{};
    clear[0].color.float32[0]=static_cast<float>((clearColor>>16)&255u)/255.0f;
    clear[0].color.float32[1]=static_cast<float>((clearColor>>8)&255u)/255.0f;
    clear[0].color.float32[2]=static_cast<float>(clearColor&255u)/255.0f;
    clear[0].color.float32[3]=1.0f;
    clear[1].depthStencil={1,0};
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};begin.renderPass=pass_;begin.framebuffer=framebuffers_[image];
    begin.renderArea.extent=extent_;begin.clearValueCount=(sampleDepth_&&!shadowOnly_)?3:2;begin.pClearValues=clear;
    vkCmdBeginRenderPass(command,&begin,VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,opaquePipeline_);
    vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,layout_,0,1,&descriptorSet_,0,nullptr);
    const VkDeviceSize offset=0;vkCmdBindVertexBuffers(command,0,1,&vertexBuffer_,&offset);
    vkCmdBindIndexBuffer(command,indexBuffer_,0,VK_INDEX_TYPE_UINT32);
    const Push base{matrix,{0,1,0,0},{0,0,0,0},{0,0,0,0},{1,1,1,1}};
    vkCmdPushConstants(command,layout_,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(Push),&base);
    if(!overlayOnly_&&opaqueCount_)vkCmdDrawIndexed(command,opaqueCount_,1,0,0,0);
    const auto drawLayer=[&](const SceneScrollLayer& layer){
        const auto wrap=[](double value){return static_cast<float>(value-std::floor(value));};
        const Push transform{matrix,{0,layer.alpha,1,0},layer.uvRegion,
                             {wrap(animationTicks*layer.uPerFrame),wrap(animationTicks*layer.vPerFrame),0,0},{0,1,1,1}};
        vkCmdPushConstants(command,layout_,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(Push),&transform);
        vkCmdDrawIndexed(command,layer.indexCount,1,layer.firstIndex,0,0);
    };
    if(!overlayOnly_&&!shadowOnly_)for(const auto& layer:scrollLayers_)if(layer.blend==LayerBlend::Opaque)drawLayer(layer);
    std::array<std::array<float,16>,static_cast<std::size_t>(HudAnchor::Count)> hudMatrices{};
    if(fitMenuViewport_)output=kMenuSize;
    for(std::size_t i=0;i<hudMatrices.size();++i)hudMatrices[i]=HudProjection(output,static_cast<HudAnchor>(i));
    const auto drawActors=[&](bool particles,bool screenSpace,bool shadows=false){for(const auto& actor:actors){
        if(shadowOnly_&&actor.alpha<.99f)continue;
        if(((actor.resource&0x8000u)!=0)!=particles||actor.screenSpace!=screenSpace)continue;
        const bool isShadow=actor.resource==static_cast<std::uint16_t>(0x8000u|(0x0a3u<<4));
        if(isShadow!=shadows)continue;
        const auto mesh=dynamicMeshes_.find(actor.resource);
        if(mesh==dynamicMeshes_.end())throw std::runtime_error("Missing character model "+std::to_string(actor.resource));
        const auto anchor=static_cast<std::size_t>(actor.anchor);
        if(anchor>=hudMatrices.size())throw std::runtime_error("Invalid HUD anchor "+std::to_string(anchor));
        const auto inverseScale=[](float value){return std::abs(value)>1e-8f?1.f/value:0.f;};
        const Push transform{ActorMatrix(screenSpace?hudMatrices[anchor]:matrix,actor),
                             {actor.white?1.0f:0.0f,actor.alpha,0,actor.clipEnabled?1.0f:0.0f},
                             {actor.yaw,actor.pitch,actor.roll,screenSpace?0.0f:1.0f},actor.clipXZ,
                             {(!particles&&!screenSpace)?1.f:0.f,inverseScale(actor.scaleX),inverseScale(actor.scaleY),inverseScale(actor.scaleZ)}};
        vkCmdPushConstants(command,layout_,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(Push),&transform);
        vkCmdDrawIndexed(command,mesh->second.indexCount,1,mesh->second.firstIndex,0,0);
    }};
    if(!overlayOnly_){
    drawActors(false,false);
    if(shadowOnly_){vkCmdEndRenderPass(command);return;}
    for(const auto& layer:scrollLayers_){
        if(layer.blend==LayerBlend::Opaque)continue;
        const bool additive=layer.blend==LayerBlend::Additive&&particlePipeline_!=VK_NULL_HANDLE;
        vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,additive?particlePipeline_:alphaPipeline_);
        drawLayer(layer);
    }
    if(particlePipeline_){vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,particlePipeline_);drawActors(true,false);}
    if(shadowPipeline_){vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,shadowPipeline_);drawActors(true,false,true);}
    }
    if(hudPipeline_&&!excludeHud_){vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,hudPipeline_);drawActors(false,true);}
    vkCmdEndRenderPass(command);
}
} // namespace magebros::vulkan
