#pragma once
#include "level/scene_data.hpp"
#include <algorithm>
#include <cmath>
namespace magebros::vulkan {
struct alignas(16) LightFrame {
 std::array<float,4> info{};
 struct Light {std::array<float,4> positionRadius{},color{};};
 std::array<Light,16> lights{};
 std::array<std::array<float,4>,3> normalBasis{};
 std::array<float,4> viewOrigin{};
};
inline LightFrame CollectPointLights(const std::vector<SceneDraw>& actors,const std::array<float,16>& matrix,PixelSize output,bool enabled){
 LightFrame out{};out.info[1]=enabled?1.f:0.f;
 struct Source{std::array<float,3> p,color;float radius;};std::vector<Source> sources;
 if(enabled)for(const auto& a:actors){
  if(a.screenSpace||!(a.resource&0x8000u)||a.alpha<=.01f)continue;
  const unsigned id=(a.resource&0x7fffu)>>4;float radius=0;std::array<float,3> color{};
  switch(id){
   case 0x187:radius=160;color={1,.48f,.12f};break;
   case 0x15c:radius=100;color={.30f,.65f,1.1f};break;
   case 0x184:radius=100;color={1.1f,.35f,.25f};break;
   case 0x194:radius=90;color={.30f,.60f,.9f};break;
   case 0x195:radius=90;color={.9f,.30f,.2f};break;
   case 0x190:radius=140;color={1.3f,.6f,.15f};break;
   case 0x192:radius=120;color={1.1f,.45f,.1f};break;
   case 0x1a5:radius=80;color={.25f,.3f,.5f};break;
   default:continue;
  }
  for(auto& c:color)c*=std::clamp(a.alpha,0.f,1.f);
  Source* merge=nullptr;for(auto& s:sources){float d=0;for(int i=0;i<3;++i)d+=(s.p[i]-a.position[i])*(s.p[i]-a.position[i]);if(d<400){merge=&s;break;}}
  if(merge){for(int i=0;i<3;++i)merge->color[i]=std::min(1.5f,merge->color[i]+color[i]);merge->radius=std::max(merge->radius,radius);}
  else sources.push_back({a.position,color,radius});
 }
 std::stable_sort(sources.begin(),sources.end(),[](const auto& a,const auto& b){return a.color[0]+a.color[1]+a.color[2]>b.color[0]+b.color[1]+b.color[2];});
 const float vs=2.41421356f,hs=vs*float(output.height)/std::max(1u,output.width);
 for(int i=0;i<3;++i){out.normalBasis[0][i]=matrix[i*4]/hs;out.normalBasis[1][i]=matrix[i*4+1]/vs;out.normalBasis[2][i]=matrix[i*4+3];}
 out.viewOrigin={matrix[12]/hs,matrix[13]/vs,matrix[15],0};
 unsigned count=0;for(const auto& s:sources){if(count==16)break;std::array<float,4> clip{};for(int i=0;i<4;++i)clip[i]=matrix[i]*s.p[0]+matrix[4+i]*s.p[1]+matrix[8+i]*s.p[2]+matrix[12+i];if(clip[3]+s.radius<10)continue;
  out.lights[count].positionRadius={clip[0]/hs,clip[1]/vs,clip[3],s.radius};out.lights[count].color={s.color[0],s.color[1],s.color[2],1};++count;
 }out.info[0]=float(count);return out;
}
}
