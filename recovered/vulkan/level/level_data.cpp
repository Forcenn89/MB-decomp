#include "level_data.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace magebros::vulkan {
namespace {
constexpr float kCell=40.0f,kHalf=20.0f,kStep=25.0f,kInset=1.0f/256.0f;
constexpr float kPi=3.14159265358979323846f,kHalfPi=kPi*0.5f;
constexpr std::size_t kMaxRows=10000;

enum class Axis { X,Y,Z };
struct Rotation {Axis axis;float angle;};
void Rotate(std::array<float,3>& p,Rotation r){
    const auto v=p;const float c=std::cos(r.angle),s=std::sin(r.angle);
    switch(r.axis){
    case Axis::X:p[1]=v[1]*c-v[2]*s;p[2]=v[1]*s+v[2]*c;break;
    case Axis::Y:p[0]=v[0]*c+v[2]*s;p[2]=-v[0]*s+v[2]*c;break;
    case Axis::Z:p[0]=v[0]*c-v[1]*s;p[1]=v[0]*s+v[1]*c;break;
    }
}
void AddRect(TerrainMesh& mesh,float sx,float sz,float u0,float u1,float v0,float v1,
             float x,float y,float z,std::initializer_list<Rotation> rotations,float inset=kInset){
    if(mesh.vertices.size()>(std::numeric_limits<std::uint32_t>::max)()-4u)
        throw std::runtime_error("Level geometry exceeds index limit.");
    const float hx=sx*0.5f,hz=sz*0.5f;
    const std::array<std::array<float,3>,4> positions{{{{-hx,0,hz}},{{hx,0,hz}},{{-hx,0,-hz}},{{hx,0,-hz}}}};
    const std::array<std::array<float,2>,4> uv{{{{u0+inset,v0+inset}},{{u1-inset,v0+inset}},
                                                {{u0+inset,v1-inset}},{{u1-inset,v1-inset}}}};
    const auto start=static_cast<std::uint32_t>(mesh.vertices.size());
    for(std::size_t i=0;i<4;++i){
        auto p=positions[i];for(auto r:rotations)Rotate(p,r);
        p[0]+=x;p[1]+=y;p[2]+=z;mesh.vertices.push_back({p,uv[i]});
    }
    for(auto i:{0u,1u,3u,0u,3u,2u})mesh.indices.push_back(start+i);
}
void SideWalls(const LevelData& level,TerrainMesh& main,TerrainMesh& under){
    for(int x=0;x<5;++x){
        const float cx=x*kCell+kHalf;
        AddRect(main,kCell,320,0.75f,1,0,1,cx,160,0,{{Axis::Y,kPi},{Axis::X,kHalfPi}});
        AddRect(main,kCell,320,0.75f,1,0,1,cx,160,level.Rows()*kCell,{{Axis::X,-kHalfPi}});
    }
    for(int side=0;side<2;++side){
        const float row=side*kCell+kHalf,edge=5*kCell,end=level.Rows()*kCell;
        AddRect(main,kCell,320,0.5f,0.75f,0,1,edge,160,-row,{{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
        AddRect(main,kCell,320,0.5f,0.75f,0,1,edge,160,end+row,{{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
        AddRect(under,kCell,200,0,0.25f,0,1,edge,-100,-row,{{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
        AddRect(under,kCell,200,0,0.25f,0,1,edge,-100,end+row,{{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
    }
}
void Underground(const LevelData& map,TerrainMesh& mesh,int x,int z,float px,float pz){
    const int h=map.Height(x,z);
    if(h<0){
        if(x==0)AddRect(mesh,kCell,200,0.125f,0.375f,0,1,px-kHalf,-100,pz,
                       {{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
        return;
    }
    if(map.Height(x+1,z)<0)AddRect(mesh,kCell,200,0.125f,0.375f,0,1,px+kHalf,-100,pz,{{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
    if(map.Height(x,z+1)<0)AddRect(mesh,kCell,200,0.625f,0.875f,0,1,px,-100,pz+kHalf,{{Axis::Y,kPi},{Axis::X,kHalfPi}});
    if(map.Height(x,z-1)<0)AddRect(mesh,kCell,200,0.625f,0.875f,0,1,px,-100,pz-kHalf,{{Axis::X,-kHalfPi}});
}
void Walls(const LevelData& map,TerrainMesh& mesh,int h,int x,int z,float px,float pz){
    const float y=h*kStep+12.5f;
    if(map.Height(x+1,z)<=h)AddRect(mesh,kCell,kStep,0,0.25f,0.25f,0.40625f,px+kHalf,y,pz,{{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
    if(map.Height(x,z+1)<=h)AddRect(mesh,kCell,kStep,0.25f,0.5f,0.25f,0.40625f,px,y,pz+kHalf,{{Axis::Y,kPi},{Axis::X,kHalfPi}});
    if(map.Height(x,z-1)<=h)AddRect(mesh,kCell,kStep,0.25f,0.5f,0.25f,0.40625f,px,y,pz-kHalf,{{Axis::X,-kHalfPi}});
}
} // namespace

int LevelData::Height(int x,int z) const {
    if(x<0||x>=5||z<0||z>=Rows())return -1;
    const char v=cells[static_cast<std::size_t>(z)*5+x].floor;
    return v>='0'&&v<='9'?v-'0':-1;
}
std::uint16_t LevelResourceId(int world,int level){
    static constexpr std::uint16_t ids[4][10]={{0x11c,0x115,0x116,0x117,0x118,0x119,0x11a,0x11b,0x114,0x109},
      {0x11d,0x11e,0x11f,0x120,0x121,0x122,0x123,0x124,0x125,0x126},
      {0x12c,0x12d,0x12e,0x12f,0x130,0x131,0x132,0x133,0x134,0x135},
      {0x253,0x255,0x256,0x257,0x258,0x259,0x25a,0x25b,0x25c,0x23f}};
    return world>=0&&world<4&&level>=0&&level<10?ids[world][level]:0;
}
bool ParseLevel(std::string_view bytes,int world,int level,LevelData& result,std::string& error){
    try{
        if(!LevelResourceId(world,level))throw std::runtime_error("Invalid world or level.");
        std::vector<std::string_view> rows;std::size_t start=0;bool sentinel=false;
        while(start<bytes.size()){
            const auto end=bytes.find('\n',start);
            auto row=bytes.substr(start,end==std::string_view::npos?bytes.size()-start:end-start);
            if(!row.empty()&&row.back()=='\r')row.remove_suffix(1);
            if(!row.empty()&&row.front()=='_'){sentinel=true;break;}
            if(row.empty())break;
            if(row.size()<8||row[1]!='|'||row[7]!='|')throw std::runtime_error("Malformed map row.");
            if(rows.size()>=kMaxRows)throw std::runtime_error("Map contains too many rows.");
            rows.push_back(row);
            if(end==std::string_view::npos)break;
            start=end+1;
        }
        if(rows.empty()||!sentinel)throw std::runtime_error("Map is empty or missing its end marker.");
        LevelData parsed;parsed.world=world;parsed.level=level;parsed.walls.resize(rows.size());parsed.cells.resize(rows.size()*5);
        for(std::size_t z=0;z<rows.size();++z){
            const auto row=rows[rows.size()-1-z];parsed.walls[z]=row[0];parsed.hasWater|=row[0]=='W';
            for(std::size_t x=0;x<5;++x){
                auto& cell=parsed.cells[z*5+x];cell.floor=row[x+2];
                // One supplied map has a 12-character row; the original code
                // reads its terminating zero for the missing fifth object.
                cell.object=(x+8<row.size())?row[x+8]:'\0';
            }
        }
        result=std::move(parsed);error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
bool BuildLevelGeometry(LevelData& level,LevelGeometry& result,std::string& error){
    try{
        if(level.Rows()<=0||level.cells.size()!=level.walls.size()*5 || level.world<0||level.world>=4)
            throw std::runtime_error("Invalid level data.");
        LevelData patched=level;LevelGeometry g;
        constexpr std::uint16_t mainTex[]={0x009c,0x00fb,0x00fc,0x02b5};
        constexpr std::uint16_t underTex[]={0x015b,0x0291,0x015b,0x0291};
        g.main.texture=mainTex[level.world];g.underground.texture=underTex[level.world];g.goal.texture=0x01a4;
        SideWalls(patched,g.main,g.underground);
        for(int z=0;z<patched.Rows();++z){
            const float pz=z*kCell+kHalf;
            AddRect(g.main,kCell,240,0.5f,0.75f,0,1,0,120,pz,{{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
        }
        for(int z=0;z<patched.Rows();++z)for(int x=0;x<5;++x){
            const float px=x*kCell+kHalf,pz=z*kCell+kHalf;
            Underground(patched,g.underground,x,z,px,pz);
            const auto h=patched.Height(x,z);
            if(h<0)continue;
            for(int wall=0;wall<h;++wall)Walls(patched,g.main,wall,x,z,px,pz);
            AddRect(g.main,kCell,kCell,0,0.25f,0,0.25f,px,h*kStep,pz,{});
        }
        for(int z=0;z<patched.Rows();++z)for(int x=0;x<5;++x){
            auto& cell=patched.cells[static_cast<std::size_t>(z)*5+x];
            if(cell.floor!='H')continue;
            const int h=patched.Height(x,z-1);const float px=x*kCell+kHalf,pz=z*kCell+kHalf;
            AddRect(g.main,kCell,kCell,0,0.25f,0.75f,1,px,h*kStep,pz,{});
            AddRect(g.main,kCell,10,0.25f,0.5f,0.75f,0.8125f,px+kHalf,h*kStep-5,pz,{{Axis::Y,-kHalfPi},{Axis::Z,-kHalfPi}});
            cell.floor=static_cast<char>(h+'0');
        }
        for(int z=0;z<patched.Rows();++z)for(int x=0;x<5;++x){
            const auto type=patched.cells[static_cast<std::size_t>(z)*5+x].object;
            if(type=='-'||type=='!'||type=='\0')continue;
            const float px=x*kCell+kHalf,pz=z*kCell+kHalf,py=patched.Height(x,z)*kStep;
            g.objects.push_back({type,{px,py,pz}});
            if(type=='#')AddRect(g.goal,88,88,0,1,0,1,px,py+0.1f,pz,{},0.0f);
        }
        level=std::move(patched);result=std::move(g);error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}
} // namespace magebros::vulkan
