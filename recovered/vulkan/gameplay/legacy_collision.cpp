#include "legacy_compat.hpp"
#include "../../include/recovered_geometry.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace magebros::vulkan::legacy {
namespace {
Vector3D World(const std::array<float,3>& p,const DrawPart& t){
 const float cr=std::cos(t.roll),sr=std::sin(t.roll),cp=std::cos(t.pitch),sp=std::sin(t.pitch),cy=std::cos(t.yaw),sy=std::sin(t.yaw);
 const float x=(cr*p[0]-sr*p[1])*t.scale,y=(sr*p[0]+cr*p[1])*t.scale,z=p[2]*t.scale;
 const float yp=cp*y-sp*z,zp=sp*y+cp*z;
 return {cy*x+sy*zp+t.position.x,yp+t.position.y,-sy*x+cy*zp+t.position.z};
}
Vector3D Local(const D3DVECTOR& p,const DrawPart& t){
 const float cr=std::cos(t.roll),sr=std::sin(t.roll),cp=std::cos(t.pitch),sp=std::sin(t.pitch),cy=std::cos(t.yaw),sy=std::sin(t.yaw);
 const float x=p.x-t.position.x,y=p.y-t.position.y,z=p.z-t.position.z;
 const float xy=cy*x-sy*z,zy=sy*x+cy*z,yp=cp*y+sp*zy,zp=-sp*y+cp*zy;
 return {(cr*xy+sr*yp)/t.scale,(-sr*xy+cr*yp)/t.scale,zp/t.scale};
}
bool BoundsOverlap(const Triangle& a,const Triangle& b){
 for(int axis=0;axis<3;++axis){const float amin=(std::min)({a.v1[axis],a.v2[axis],a.v3[axis]});const float amax=(std::max)({a.v1[axis],a.v2[axis],a.v3[axis]});
  const float bmin=(std::min)({b.v1[axis],b.v2[axis],b.v3[axis]});const float bmax=(std::max)({b.v1[axis],b.v2[axis],b.v3[axis]});
  if(amax<bmin||bmax<amin)return false;
 }
 return true;
}
} // namespace

void JObject3DX::SetCollisionModel(WORD id){
 if(!list_||!list_->loader){collision_.reset();return;}
 auto found=list_->collisions.find(id);
 if(found==list_->collisions.end()){
  auto loaded=list_->loader(id);
  if(loaded.vertices.empty()||loaded.indices.empty()||loaded.indices.size()%3)throw std::runtime_error("Invalid collision model "+std::to_string(id));
  for(auto index:loaded.indices)if(index>=loaded.vertices.size())throw std::runtime_error("Invalid collision model index");
  found=list_->collisions.emplace(id,std::make_shared<CollisionShape>(std::move(loaded))).first;
 }
 collision_=found->second;
}
int JObject3DX::CheckCollision_Sphere(const D3DVECTOR& center,const float& radius) const{
 if(!collision_||!std::isfinite(part_.scale)||part_.scale==0)return 0;
 const Vector3D point=Local(center,part_);Vector3D hit{};
 for(std::size_t i=0;i<collision_->indices.size();i+=3){
  const auto& a=collision_->vertices[collision_->indices[i]];const auto& b=collision_->vertices[collision_->indices[i+1]];const auto& c=collision_->vertices[collision_->indices[i+2]];
  Triangle t({a[0],a[1],a[2]},{b[0],b[1],b[2]},{c[0],c[1],c[2]});
  if(t.intersect(point,radius/std::fabs(part_.scale),hit))return 1;
 }
 return 0;
}
int JObject3DX::CheckCollision(const JObject3DX& other) const{
 if(!collision_||!other.collision_||!std::isfinite(part_.scale)||!std::isfinite(other.part_.scale)||
    part_.scale==0||other.part_.scale==0)return 0;
 std::vector<Vector3D> own;own.reserve(collision_->vertices.size());for(const auto& p:collision_->vertices)own.push_back(World(p,part_));
 std::vector<Vector3D> theirs;theirs.reserve(other.collision_->vertices.size());for(const auto& p:other.collision_->vertices)theirs.push_back(World(p,other.part_));
 for(std::size_t i=0;i<collision_->indices.size();i+=3){
  Triangle a(own[collision_->indices[i]],own[collision_->indices[i+1]],own[collision_->indices[i+2]]);
  for(std::size_t j=0;j<other.collision_->indices.size();j+=3){
   Triangle b(theirs[other.collision_->indices[j]],theirs[other.collision_->indices[j+1]],theirs[other.collision_->indices[j+2]]);
   if(BoundsOverlap(a,b)&&a.intersect(b))return 1;
  }
 }
 return 0;
}
} // namespace magebros::vulkan::legacy
