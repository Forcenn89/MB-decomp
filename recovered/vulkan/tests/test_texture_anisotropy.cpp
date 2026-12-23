// Optional Linux Vulkan test; link with -Wl,--wrap=vkCreateSampler.
#include "../level/level_pipeline.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <cassert>
#include <cstring>
#include <stdexcept>
#include <cmath>
#include <set>
#include <filesystem>
#include "../shadow_matrix.hpp"
using namespace magebros::vulkan;
void Check(VkResult value){if(value!=VK_SUCCESS)throw std::runtime_error("Vulkan error "+std::to_string(value));}
std::vector<std::uint32_t> Shader(const char* path){std::ifstream f(path,std::ios::binary);std::vector<char> b{std::istreambuf_iterator<char>(f),{}};assert(b.size()%4==0&&!b.empty());std::vector<std::uint32_t> out(b.size()/4);std::memcpy(out.data(),b.data(),b.size());return out;}
struct Device {
    VkInstance instance{};VkPhysicalDevice physical{};VkDevice device{};VkQueue queue{};VkCommandPool pool{};unsigned family=0;
    Device(){
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.pApplicationName="MageBros render regression";app.apiVersion=VK_API_VERSION_1_1;
        VkInstanceCreateInfo create{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};create.pApplicationInfo=&app;Check(vkCreateInstance(&create,nullptr,&instance));
        unsigned count=0;Check(vkEnumeratePhysicalDevices(instance,&count,nullptr));assert(count);std::vector<VkPhysicalDevice> devices(count);Check(vkEnumeratePhysicalDevices(instance,&count,devices.data()));physical=devices[0];
        VkPhysicalDeviceProperties info;vkGetPhysicalDeviceProperties(physical,&info);std::cout<<"Vulkan device: "<<info.deviceName<<" API "<<VK_VERSION_MAJOR(info.apiVersion)<<'.'<<VK_VERSION_MINOR(info.apiVersion)<<std::endl;
        vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,nullptr);std::vector<VkQueueFamilyProperties> queues(count);vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,queues.data());
        while(family<count&&!(queues[family].queueFlags&VK_QUEUE_GRAPHICS_BIT))++family;assert(family<count);
        float priority=1;VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};q.queueFamilyIndex=family;q.queueCount=1;q.pQueuePriorities=&priority;
        VkPhysicalDeviceFeatures available{},enabled{};vkGetPhysicalDeviceFeatures(physical,&available);enabled.samplerAnisotropy=available.samplerAnisotropy;VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};d.pEnabledFeatures=&enabled;d.queueCreateInfoCount=1;d.pQueueCreateInfos=&q;Check(vkCreateDevice(physical,&d,nullptr,&device));vkGetDeviceQueue(device,family,0,&queue);
        VkCommandPoolCreateInfo p{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};p.queueFamilyIndex=family;p.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;Check(vkCreateCommandPool(device,&p,nullptr,&pool));
    }
    unsigned Memory(unsigned bits,VkMemoryPropertyFlags flags){VkPhysicalDeviceMemoryProperties p;vkGetPhysicalDeviceMemoryProperties(physical,&p);for(unsigned i=0;i<p.memoryTypeCount;++i)if((bits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags)return i;throw std::runtime_error("No Vulkan memory type");}
    ~Device(){if(device){vkDeviceWaitIdle(device);vkDestroyCommandPool(device,pool,nullptr);vkDestroyDevice(device,nullptr);}if(instance)vkDestroyInstance(instance,nullptr);}
};
struct Target {
    Device& d;unsigned width,height;VkImage image{};VkDeviceMemory imageMemory{},hostMemory{};VkBuffer host{};VkCommandBuffer command{};
    Target(Device& owner,unsigned w,unsigned h):d(owner),width(w),height(h){
        VkImageCreateInfo i{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};i.imageType=VK_IMAGE_TYPE_2D;i.format=VK_FORMAT_R8G8B8A8_UNORM;i.extent={w,h,1};i.mipLevels=i.arrayLayers=1;i.samples=VK_SAMPLE_COUNT_1_BIT;i.tiling=VK_IMAGE_TILING_OPTIMAL;i.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        Check(vkCreateImage(d.device,&i,nullptr,&image));VkMemoryRequirements r;vkGetImageMemoryRequirements(d.device,image,&r);
        VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=r.size;a.memoryTypeIndex=d.Memory(r.memoryTypeBits,0);Check(vkAllocateMemory(d.device,&a,nullptr,&imageMemory));Check(vkBindImageMemory(d.device,image,imageMemory,0));
        VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};b.size=w*h*4;b.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT;Check(vkCreateBuffer(d.device,&b,nullptr,&host));vkGetBufferMemoryRequirements(d.device,host,&r);
        a.allocationSize=r.size;a.memoryTypeIndex=d.Memory(r.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);Check(vkAllocateMemory(d.device,&a,nullptr,&hostMemory));Check(vkBindBufferMemory(d.device,host,hostMemory,0));
        VkCommandBufferAllocateInfo c{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};c.commandPool=d.pool;c.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;c.commandBufferCount=1;Check(vkAllocateCommandBuffers(d.device,&c,&command));
    }
    ~Target(){vkFreeCommandBuffers(d.device,d.pool,1,&command);vkDestroyBuffer(d.device,host,nullptr);vkFreeMemory(d.device,hostMemory,nullptr);vkDestroyImage(d.device,image,nullptr);vkFreeMemory(d.device,imageMemory,nullptr);}
};





unsigned anisotropicSamplers=0;float selectedAnisotropy=1;
extern "C" VKAPI_ATTR VkResult VKAPI_CALL __real_vkCreateSampler(VkDevice,const VkSamplerCreateInfo*,const VkAllocationCallbacks*,VkSampler*);
extern "C" VKAPI_ATTR VkResult VKAPI_CALL __wrap_vkCreateSampler(VkDevice device,const VkSamplerCreateInfo* info,const VkAllocationCallbacks* allocator,VkSampler* sampler){
 if(info->anisotropyEnable){++anisotropicSamplers;selectedAnisotropy=info->maxAnisotropy;assert(info->magFilter==VK_FILTER_LINEAR&&info->minFilter==VK_FILTER_LINEAR);}
 return __real_vkCreateSampler(device,info,allocator,sampler);
}
std::vector<unsigned char> Render(Target& output,LevelPipeline& pipeline,const std::array<float,16>& matrix){auto cmd=output.command;Check(vkResetCommandBuffer(cmd,0));VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};Check(vkBeginCommandBuffer(cmd,&begin));pipeline.Record(cmd,0,matrix,{}, {256,256},0,0);VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={256,256,1};vkCmdCopyImageToBuffer(cmd,output.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,output.host,1,&copy);Check(vkEndCommandBuffer(cmd));VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;Check(vkQueueSubmit(output.d.queue,1,&submit,VK_NULL_HANDLE));Check(vkQueueWaitIdle(output.d.queue));void* ptr{};Check(vkMapMemory(output.d.device,output.hostMemory,0,256*256*4,0,&ptr));auto* bytes=(unsigned char*)ptr;std::vector<unsigned char> result(bytes,bytes+256*256*4);vkUnmapMemory(output.d.device,output.hostMemory);return result;}
int main(int argc,char** argv){assert(argc==3);Device d;VkPhysicalDeviceFeatures features{};vkGetPhysicalDeviceFeatures(d.physical,&features);if(!features.samplerAnisotropy){std::cout<<"SKIP: anisotropy unsupported\n";return 0;}VkPhysicalDeviceProperties properties{};vkGetPhysicalDeviceProperties(d.physical,&properties);float maximum=std::min(16.f,properties.limits.maxSamplerAnisotropy);
 auto vert=Shader(argv[1]),frag=Shader(argv[2]);Target target(d,256,256);SceneData s;s.textureWidth=s.textureHeight=512;s.rgba.resize(512*512*4);for(int y=0;y<512;++y)for(int x=0;x<512;++x){auto i=(y*512+x)*4;s.rgba[i]=(x/2%2)?255:0;s.rgba[i+1]=(y/2%2)?255:0;s.rgba[i+2]=128;s.rgba[i+3]=255;}
 for(auto p:std::vector<std::array<float,3>>{{-60,-25,50},{60,-25,50},{-60,-25,800},{60,-25,800}})s.vertices.push_back({p,{},{1,1,1,1}});s.vertices[0].uv={0,0};s.vertices[1].uv={1,0};s.vertices[2].uv={0,1};s.vertices[3].uv={1,1};s.indices={0,1,2,2,1,3};s.opaqueIndexCount=6;
 std::array<float,16> matrix{};matrix[0]=matrix[5]=2.41421356f;matrix[10]=1000.f/990;matrix[11]=1;matrix[14]=-10000.f/990;
 LevelPipeline off(d.physical,d.device,d.queue,d.pool,VK_FORMAT_R8G8B8A8_UNORM,{256,256},{256,256},{target.image},vert,frag,s,true);
 auto baseline=Render(target,off,matrix);assert(anisotropicSamplers==0);
 LevelPipeline on(d.physical,d.device,d.queue,d.pool,VK_FORMAT_R8G8B8A8_UNORM,{256,256},{256,256},{target.image},vert,frag,s,true,false,false,false,false,VK_NULL_HANDLE,maximum);
 auto filtered=Render(target,on,matrix);assert(anisotropicSamplers==1&&selectedAnisotropy==maximum);unsigned changed=0;for(unsigned i=0;i<baseline.size();i+=4)changed+=baseline[i]!=filtered[i]||baseline[i+1]!=filtered[i+1];assert(changed>100);
 LevelPipeline overlay(d.physical,d.device,d.queue,d.pool,VK_FORMAT_R8G8B8A8_UNORM,{256,256},{256,256},{target.image},vert,frag,s,true,false,true,false,false,VK_NULL_HANDLE,maximum);
 LevelPipeline depth(d.physical,d.device,d.queue,d.pool,VK_FORMAT_R8G8B8A8_UNORM,{256,256},{256,256},{target.image},vert,frag,s,true,false,false,true,true,VK_NULL_HANDLE,maximum);
 assert(anisotropicSamplers==1);
 std::cout<<"PASS Vulkan: texture anisotropy="<<selectedAnisotropy<<"x, inclined-texture pixels changed="<<changed<<", shadow and HUD samplers remain isotropic\n";
}
