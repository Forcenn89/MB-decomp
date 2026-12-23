// Optional Vulkan readback regression. Run from the project root with
// the current level.vert.spv and level.frag.spv as arguments.
#include "../level/level_pipeline.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <cassert>
#include <cstring>
#include <stdexcept>
#include <cmath>
#include <set>
#include "bitmap_assets.hpp"
#include "../player_wand_resources.hpp"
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
        VkDeviceCreateInfo d{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};d.queueCreateInfoCount=1;d.pQueueCreateInfos=&q;Check(vkCreateDevice(physical,&d,nullptr,&device));vkGetDeviceQueue(device,family,0,&queue);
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





using Matrix=std::array<float,16>;
constexpr unsigned width=640,height=480,mapSize=2048;

std::vector<unsigned char> Draw(Target& target,LevelPipeline& level,LevelPipeline& caster,Matrix matrix,const GeometryShadowFrame& frame){auto cmd=target.command;Check(vkResetCommandBuffer(cmd,0));VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};Check(vkBeginCommandBuffer(cmd,&begin));caster.Record(cmd,0,frame.lightMatrix,{}, {mapSize,mapSize},0,0);level.Record(cmd,0,matrix,{}, {width,height},0,0,frame);VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={width,height,1};vkCmdCopyImageToBuffer(cmd,target.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,target.host,1,&copy);Check(vkEndCommandBuffer(cmd));VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&cmd;Check(vkQueueSubmit(target.d.queue,1,&submit,VK_NULL_HANDLE));Check(vkQueueWaitIdle(target.d.queue));void* ptr{};Check(vkMapMemory(target.d.device,target.hostMemory,0,width*height*4,0,&ptr));auto* b=(unsigned char*)ptr;std::vector<unsigned char> bytes(b,b+width*height*4);vkUnmapMemory(target.d.device,target.hostMemory);return bytes;}
SceneData Corner(){SceneData s;s.textureWidth=s.textureHeight=1;s.rgba={255,255,255,255};auto quad=[&](std::array<std::array<float,3>,4> ps){unsigned base=s.vertices.size();for(auto p:ps)s.vertices.push_back({p,{.5,.5},{.6,.6,.6,1}});for(unsigned i:{0,1,2,2,1,3})s.indices.push_back(base+i);};quad({{{0,0,0},{200,0,0},{0,0,300},{200,0,300}}});quad({{{0,0,0},{0,320,0},{0,0,300},{0,320,300}}});quad({{{0,0,0},{200,0,0},{0,320,0},{200,320,0}}});s.opaqueIndexCount=s.indices.size();return s;}
void CheckContacts(const std::vector<unsigned char>& before,const std::vector<unsigned char>& after,const Matrix& light){float angle=.6108652353f,vs=2.41421356f,hs=vs*height/width;std::array<float,3> eye{140+std::cos(angle)*340,120+std::sin(angle)*340,100};float texel=2.f/(mapSize*std::sqrt(light[0]*light[0]+light[4]*light[4]+light[8]*light[8]));int oldBright[2]{},newBright[2]{},probes[2]{},outside=0;
 for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x){float nx=2.f*(x+.5f)/width-1,ny=2.f*(y+.5f)/height-1;std::array<float,3> dir{-std::cos(angle)+std::sin(angle)*ny/vs,-std::sin(angle)-std::cos(angle)*ny/vs,nx/hs};float best=1e10f;int surface=-1;std::array<float,3> point{};for(int axis=0;axis<3;++axis){if(std::abs(dir[axis])<1e-8)continue;float t=-eye[axis]/dir[axis];if(t<0||t>best)continue;std::array<float,3> p{};for(int k=0;k<3;++k)p[k]=eye[k]+dir[k]*t;if(p[0]<-.001||p[0]>200.001||p[1]<-.001||p[1]>320.001||p[2]<-.001||p[2]>300.001)continue;point=p;best=t;surface=axis;}
 if(surface<0)continue;unsigned i=(y*width+x)*4;
 if(point[2]>texel*4.05f){outside+=before[i]!=after[i];continue;}
 if(surface==2||point[2]<.01||point[2]>texel*1.75f)continue;
 float hx=point[0]+2*point[2],hy=point[1]+2*point[2];if(hx<.03||hx>199.97||hy<.03||hy>319.97)continue;
 ++probes[surface];int expected=std::lround(.6f*(1-.7f*.65f)*255);oldBright[surface]+=before[i]>expected+2;newBright[surface]+=after[i]>expected+2;
 }
 for(int surface=0;surface<2;++surface){std::cout<<"contact "<<(surface==0?"back wall":"floor")<<" pixels="<<probes[surface]<<" bright before="<<oldBright[surface]<<" after="<<newBright[surface]<<std::endl;assert(probes[surface]>20);assert(newBright[surface]==0);}
 assert(oldBright[0]+oldBright[1]>50);assert(outside==0);
}
int main(int argc,char** argv){assert(argc==3);Device d;auto vert=Shader(argv[1]),frag=Shader(argv[2]);GeometryShadowFrame frame{};frame.lightMatrix=DirectionalShadowMatrix(100,float(width)/height);frame.parameters={1,1.f/mapSize,.00002f,.65f};frame.startWall={200,320,0,1};
 for(int sceneIndex=0;sceneIndex<2;++sceneIndex){SceneData scene=Corner();if(sceneIndex){std::ifstream f("baseline_stage1/assets/maps_candidate/RT_RCDATA_278_0409.txt",std::ios::binary);std::string source{std::istreambuf_iterator<char>(f),{}},error;LevelData level;assert(ParseLevel(source,0,2,level,error));auto model=[](std::uint16_t id){id=OriginalPlayerWand(id);std::ifstream f("baseline_stage1/assets/directx_models/RT_RCDATA_"+std::to_string(id)+"_0409.x",std::ios::binary);std::string bytes{std::istreambuf_iterator<char>(f),{}},error;Model m;RenderModel out;if(!ParseTextModel(bytes,m,error)||!BuildRenderModel(m,out,error))throw std::runtime_error(error);return out;};std::array<SceneBitmap,34> labels{};for(auto& label:labels){label.width=960;label.height=64;label.pixelScale=2;label.pixels.assign(960*64,0xff00ff00u);}if(!BuildLevelScene(level,false,LoadSceneBitmapAsset,model,scene,error,nullptr,nullptr,&labels))throw std::runtime_error(error);}
 Target output(d,width,height),shadow(d,mapSize,mapSize);LevelPipeline caster(d.physical,d.device,d.queue,d.pool,VK_FORMAT_R8G8B8A8_UNORM,{mapSize,mapSize},{mapSize,mapSize},{shadow.image},vert,frag,scene,true,true,false,true,true);LevelPipeline old(d.physical,d.device,d.queue,d.pool,VK_FORMAT_R8G8B8A8_UNORM,{width,height},{width,height},{output.image},vert,frag,scene,true,true,false,true,false,caster.DepthView());LevelPipeline level(d.physical,d.device,d.queue,d.pool,VK_FORMAT_R8G8B8A8_UNORM,{width,height},{width,height},{output.image},vert,frag,scene,true,true,false,true,false,caster.DepthView());auto camera=LevelCameraMatrix(100,width,height);frame.startWall[3]=0;auto before=Draw(output,old,caster,camera,frame);frame.startWall[3]=1;auto after=Draw(output,level,caster,camera,frame);if(!sceneIndex)CheckContacts(before,after,frame.lightMatrix);
 frame.parameters[0]=0;frame.startWall[3]=0;auto offOld=Draw(output,old,caster,camera,frame);frame.startWall[3]=1;auto offNew=Draw(output,level,caster,camera,frame);assert(offOld==offNew);frame.parameters[0]=1;
 }
 std::cout<<"PASS: first-wall contacts without bright seams; pixels outside contact band and shadows-off image unchanged; original level 1-03 rendered"<<std::endl;
}
