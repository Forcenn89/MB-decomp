// Optional real Vulkan readback checks. No window system or Windows EXE is needed.
#include "../level/level_pipeline.hpp"
#include "../gameplay/render_snapshot.hpp"
#include "bitmap_assets.hpp"
#include "../x_model.hpp"
#include "../player_wand_resources.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <filesystem>
#include <cassert>
#include <cstring>
using namespace magebros::vulkan;
namespace magebros::vulkan::legacy {
struct ObjectProbe {static void Camera(Runtime& r,float z){r.camera_.SetZ(z);r.cameraZ_=z;}};
}
namespace {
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
        VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};d.queueCreateInfoCount=1;d.pQueueCreateInfos=&q;Check(vkCreateDevice(physical,&d,nullptr,&device));vkGetDeviceQueue(device,family,0,&queue);
        VkCommandPoolCreateInfo p{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};p.queueFamilyIndex=family;p.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;Check(vkCreateCommandPool(device,&p,nullptr,&pool));
    }
    unsigned Memory(unsigned bits,VkMemoryPropertyFlags flags){VkPhysicalDeviceMemoryProperties p;vkGetPhysicalDeviceMemoryProperties(physical,&p);for(unsigned i=0;i<p.memoryTypeCount;++i)if((bits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags)return i;throw std::runtime_error("No Vulkan memory type");}
    ~Device(){if(device){vkDeviceWaitIdle(device);vkDestroyCommandPool(device,pool,nullptr);vkDestroyDevice(device,nullptr);}if(instance)vkDestroyInstance(instance,nullptr);}
};
struct Target {
    Device& d;unsigned width,height;VkImage image{};VkDeviceMemory imageMemory{},hostMemory{};VkBuffer host{};VkCommandBuffer command{};
    Target(Device& owner,unsigned w,unsigned h):d(owner),width(w),height(h){
        VkImageCreateInfo i{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};i.imageType=VK_IMAGE_TYPE_2D;i.format=VK_FORMAT_R8G8B8A8_UNORM;i.extent={w,h,1};i.mipLevels=i.arrayLayers=1;i.samples=VK_SAMPLE_COUNT_1_BIT;i.tiling=VK_IMAGE_TILING_OPTIMAL;i.usage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        Check(vkCreateImage(d.device,&i,nullptr,&image));VkMemoryRequirements r;vkGetImageMemoryRequirements(d.device,image,&r);
        VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=r.size;a.memoryTypeIndex=d.Memory(r.memoryTypeBits,0);Check(vkAllocateMemory(d.device,&a,nullptr,&imageMemory));Check(vkBindImageMemory(d.device,image,imageMemory,0));
        VkBufferCreateInfo b{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};b.size=w*h*4;b.usage=VK_BUFFER_USAGE_TRANSFER_DST_BIT;Check(vkCreateBuffer(d.device,&b,nullptr,&host));vkGetBufferMemoryRequirements(d.device,host,&r);
        a.allocationSize=r.size;a.memoryTypeIndex=d.Memory(r.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);Check(vkAllocateMemory(d.device,&a,nullptr,&hostMemory));Check(vkBindBufferMemory(d.device,host,hostMemory,0));
        VkCommandBufferAllocateInfo c{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};c.commandPool=d.pool;c.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;c.commandBufferCount=1;Check(vkAllocateCommandBuffers(d.device,&c,&command));
    }
    std::vector<unsigned char> Render(LevelPipeline& pipeline,const std::array<float,16>& matrix,const std::vector<SceneDraw>& actors,double ticks=0){
        Check(vkResetCommandBuffer(command,0));VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};Check(vkBeginCommandBuffer(command,&b));
        pipeline.Record(command,0,matrix,actors,{width,height},0,ticks);
        VkBufferImageCopy copy{};copy.imageSubresource.aspectMask=VK_IMAGE_ASPECT_COLOR_BIT;copy.imageSubresource.layerCount=1;copy.imageExtent={width,height,1};
        vkCmdCopyImageToBuffer(command,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,host,1,&copy);Check(vkEndCommandBuffer(command));
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&command;Check(vkQueueSubmit(d.queue,1,&submit,VK_NULL_HANDLE));Check(vkQueueWaitIdle(d.queue));
        void* memory=nullptr;Check(vkMapMemory(d.device,hostMemory,0,width*height*4,0,&memory));std::vector<unsigned char> result(width*height*4);std::memcpy(result.data(),memory,result.size());vkUnmapMemory(d.device,hostMemory);return result;
    }
    ~Target(){vkFreeCommandBuffers(d.device,d.pool,1,&command);vkDestroyBuffer(d.device,host,nullptr);vkFreeMemory(d.device,hostMemory,nullptr);vkDestroyImage(d.device,image,nullptr);vkFreeMemory(d.device,imageMemory,nullptr);}
};
void Quad(SceneData& s,float z,std::array<float,4> color){
    const auto base=static_cast<unsigned>(s.vertices.size());for(auto p:std::vector<std::array<float,3>>{{-.9f,-.9f,z},{.9f,-.9f,z},{-.9f,.9f,z},{.9f,.9f,z}})s.vertices.push_back({p,{.5f,.5f},color});
    for(unsigned i:{0u,1u,3u,0u,3u,2u})s.indices.push_back(base+i);
}
void Ppm(const std::filesystem::path& path,const std::vector<unsigned char>& image,unsigned width,unsigned height){std::ofstream out(path,std::ios::binary);out<<"P6\n"<<width<<' '<<height<<"\n255\n";for(std::size_t i=0;i<image.size();i+=4)out.write(reinterpret_cast<const char*>(image.data()+i),3);}
int Probes(Device& d,const std::vector<unsigned>& vert,const std::vector<unsigned>& frag){
    Target target(d,64,64);std::array<float,16> identity{};identity[0]=identity[5]=identity[10]=identity[15]=1;int failures=0;
    for(int probe=0;probe<3;++probe){
        SceneData scene;scene.textureWidth=scene.textureHeight=1;scene.rgba={255,255,255,255};
        Quad(scene,probe==0?.2f:.8f,probe==0?std::array<float,4>{0,1,0,0}:std::array<float,4>{1,0,0,1});scene.opaqueIndexCount=6;
        std::vector<SceneDraw> actors;
        if(probe==0){Quad(scene,.6f,{1,0,0,1});scene.dynamicIndexCount=6;scene.dynamicMeshes.push_back({1,6,6});actors.push_back({1,{0,0,0}});}
        else {Quad(scene,.7f,{1,1,1,1});scene.dynamicIndexCount=6;scene.dynamicMeshes.push_back({0x8001,6,6,true,false});
            Quad(scene,.5f,{0,1,0,1});Quad(scene,.4f,{0,0,1,1});scene.scrollIndexCount=12;
            scene.scrollLayers.push_back({12,6,{1,1,0,0},.003f,.007f,.6f,LayerBlend::Additive});scene.scrollLayers.push_back({18,6,{1,1,0,0},.006f,.014f,.4f,LayerBlend::Alpha});
            if(probe==2){scene.opaqueIndexCount=6;for(auto& v:scene.vertices)if(v.position[2]==.8f)v.position[2]=.1f;}
        }
        LevelPipeline pipeline(d.physical,d.device,d.queue,d.pool,VK_FORMAT_R8G8B8A8_UNORM,{64,64},{64,64},{target.image},vert,frag,scene,true);
        const auto image=target.Render(pipeline,identity,actors);const auto i=(32*64+32)*4;
        const std::array<int,3> expected=probe==0?std::array<int,3>{255,0,0}:probe==1?std::array<int,3>{153,92,102}:std::array<int,3>{255,0,0};bool ok=true;
        for(int c=0;c<3;++c)ok&=std::abs(static_cast<int>(image[i+c])-expected[c])<=2;
        std::cout<<"readback probe "<<probe<<" RGB="<<int(image[i])<<','<<int(image[i+1])<<','<<int(image[i+2])<<" expected="<<expected[0]<<','<<expected[1]<<','<<expected[2]<<" "<<(ok?"PASS":"FAIL")<<std::endl;
        failures+=!ok;
    }return failures;
}
}
int main(int argc,char** argv){
    try {
        if(argc!=4)throw std::runtime_error("Usage: test_vulkan_render vertex.spv fragment.spv output-directory");
        const auto vert=Shader(argv[1]),frag=Shader(argv[2]);const std::filesystem::path output=argv[3];std::filesystem::create_directories(output);Device device;const int failures=Probes(device,vert,frag);
        std::unordered_map<unsigned short,RenderModel> models;
        const auto loadModel=[&](unsigned short id){id=OriginalPlayerWand(id);auto found=models.find(id);if(found!=models.end())return found->second;
            std::ifstream file("baseline_stage1/assets/directx_models/RT_RCDATA_"+std::to_string(id)+"_0409.x",std::ios::binary);const std::string bytes{std::istreambuf_iterator<char>(file),{}};Model m;RenderModel render;std::string error;
            if(!ParseTextModel(bytes,m,error)||!BuildRenderModel(m,render,error))throw std::runtime_error(error);models.emplace(id,render);return render;};
        Target target(device,640,480);unsigned renders=0;
        for(int world=0;world<4;++world)for(int level=0;level<10;++level){
            std::ifstream file("baseline_stage1/assets/maps_candidate/RT_RCDATA_"+std::to_string(LevelResourceId(world,level))+"_0409.txt",std::ios::binary);const std::string bytes{std::istreambuf_iterator<char>(file),{}};LevelData data;SceneData scene;std::string error;
            if(!ParseLevel(bytes,world,level,data,error)||!BuildLevelScene(data,false,LoadSceneBitmapAsset,loadModel,scene,error))throw std::runtime_error(error);
            legacy::Runtime game(data,false,{});for(int tick=0;tick<260;++tick){game.BeginFrame();game.Tick();}
            std::vector<SceneDraw> actors;
            LevelPipeline pipeline(device.physical,device.device,device.queue,device.pool,VK_FORMAT_R8G8B8A8_UNORM,{640,480},{640,480},{target.image},vert,frag,scene,true);
            for(int view=0;view<2;++view){const float z=view?data.Rows()*20.0f:160.0f;legacy::ObjectProbe::Camera(game,z);actors.clear();for(const auto& part:game.Draws())actors.push_back(ToSceneDraw(part));
                const auto image=target.Render(pipeline,LevelCameraMatrix(z,640,480),actors,view*173);
                unsigned nonBlack=0;for(std::size_t i=0;i<image.size();i+=4)nonBlack+=image[i]||image[i+1]||image[i+2];assert(nonBlack>640*480/5);
                Ppm(output/(std::to_string(world+1)+"_"+std::to_string(level+1)+"_"+std::to_string(view)+".ppm"),image,640,480);++renders;
            }std::cout<<"rendered "<<world+1<<'-'<<level+1<<std::endl;
        }
        std::cout<<"Real Vulkan readback: "<<renders<<" level frames, "<<failures<<" failed probes\n";return failures?1:0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
