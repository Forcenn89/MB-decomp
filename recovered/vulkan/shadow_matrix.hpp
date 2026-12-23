#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace magebros::vulkan {
inline constexpr unsigned kDirectionalShadowSize=2048;
inline std::array<float,16> DirectionalShadowMatrix(float centerZ,float aspect){
 const std::array<float,3> f{-2.f/3,-2.f/3,1.f/3},r{.4472136f,0,.8944272f},u{-.5962848f,.7453560f,.2981424f};
 const float range=std::max(1.f,aspect)*300+320;
 std::array<float,3> lo{1e9f,1e9f,1e9f},hi{-1e9f,-1e9f,-1e9f};
 for(int i=0;i<8;++i){std::array<float,3> p{(i&1)?300.f:-80.f,(i&2)?350.f:-300.f,centerZ+((i&4)?range:-range)};
  for(int row=0;row<3;++row){const auto& axis=row==0?r:row==1?u:f;float d=0;for(int k=0;k<3;++k)d+=axis[k]*p[k];lo[row]=std::min(lo[row],d);hi[row]=std::max(hi[row],d);}}
 const float side=std::ceil(std::max(hi[0]-lo[0],hi[1]-lo[1])/64)*64+64,texel=side/kDirectionalShadowSize;
 const float cx=std::floor((lo[0]+hi[0])*.5f/texel)*texel,cy=std::floor((lo[1]+hi[1])*.5f/texel)*texel;
 float nearZ=lo[2]-40,depth=hi[2]+40-nearZ;std::array<float,16> m{};
 for(int i=0;i<3;++i){m[i*4]=r[i]*2/side;m[i*4+1]=u[i]*2/side;m[i*4+2]=f[i]/depth;}
 m[12]=-cx*2/side;m[13]=-cy*2/side;m[14]=-nearZ/depth;m[15]=1;return m;
}
}
