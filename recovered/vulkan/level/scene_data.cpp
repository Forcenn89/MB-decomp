#include "scene_data.hpp"
#include "ending_scene.hpp"
#include "../menu/pause_menu.hpp"
#include "../player_wand_resources.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace magebros::vulkan {
namespace {
constexpr float kPi=3.14159265358979323846f;
struct Region {std::uint32_t x,y,width,height;};
struct TexturePart {std::uint16_t id;SceneBitmap image;Region region;};
constexpr std::uint16_t kHudResources[]={0x0b9,0x1a1,0x20f,0x1a3,0x1a2,0x199,0x19a,
    0x19b,0x19c,0x19d,0x19e,0x230,0x231,0x1a0,0x20e,0x19f,0x1fd,0x1fe,0x0ba,0x0bf,0x0bb,
    0x210,0x211,0x212,0x213,0x214,0x215,0x216,0x217,0x218,0x219,0x21a,0x21b,
    0x21c,0x21d,0x21e,0x21f,0x220,0x221};
bool IsHudResource(std::uint16_t id){return id!=kWipeBitmap&&std::find(std::begin(kHudResources),std::end(kHudResources),id)!=std::end(kHudResources);}
int HudFrameCount(std::uint16_t id){
    if(id==0x1a0||id==0x20e)return 4;
    if(id==0x19f||id==0x210||id==0x211||id==0x212||id==0x214||id==0x215||id==0x216||id==0x217||id==0x21a||id==0x21b)return 2;
    if(id==0x21c)return 6;
    if(id==0x0ba||id==0x0bb)return 10;
    return 1;
}

std::array<float,2> UV(const Region& part,float u,float v,const SceneData& scene){
    return {(part.x+u*part.width)/scene.textureWidth,(part.y+v*part.height)/scene.textureHeight};
}
TexturePart LoadTexture(const SceneBitmapLoader& loader,std::uint16_t id,bool colorKey){
    auto image=loader(id);
    if(!image.width||!image.height||image.width>4096||image.height>4096||
       static_cast<std::uint64_t>(image.width)*image.height!=image.pixels.size())
        throw std::runtime_error("Invalid scene texture "+std::to_string(id));
    if(colorKey){
        const auto key=image.pixels.front()&0x00ffffffu;
        for(auto& pixel:image.pixels)if((pixel&0x00ffffffu)==key)pixel&=0x00ffffffu;
    }
    return {id,std::move(image),{}};
}

void CopyAtlas(std::vector<TexturePart>& parts,SceneData& scene){
    constexpr std::uint32_t maxSize=4096;
    std::uint64_t oneRowWidth=4;
    for(const auto& p:parts)oneRowWidth+=p.image.width+2;
    scene.textureWidth=static_cast<std::uint32_t>((std::min)(oneRowWidth,static_cast<std::uint64_t>(maxSize)));
    std::uint32_t x=1,y=1,rowHeight=0;
    for(auto& p:parts){
        // Keep a duplicated edge around every image and two white columns on
        // the right for untextured model materials. The shop no longer makes
        // all level loading fail when a single horizontal row exceeds 4096.
        if(p.image.width+4>scene.textureWidth||p.image.height+2>maxSize)
            throw std::runtime_error("Level texture is too large for the atlas: "+std::to_string(p.id));
        if(x+p.image.width+1>scene.textureWidth-2){x=1;y+=rowHeight;rowHeight=0;}
        p.region={x,y,p.image.width,p.image.height};
        x+=p.image.width+2;rowHeight=(std::max)(rowHeight,p.image.height+2);
        const auto scale=(std::max)(1u,p.image.pixelScale);
        scene.bitmapSizes.emplace(p.id,std::array<std::uint32_t,2>{p.image.width/scale,p.image.height/scale});
    }
    scene.textureHeight=parts.empty()?0:y-1+rowHeight;
    if(!scene.textureHeight||scene.textureHeight>maxSize)
        throw std::runtime_error("Level texture atlas exceeds its size limit.");
    scene.rgba.assign(static_cast<std::size_t>(scene.textureWidth)*scene.textureHeight*4,255);
    for(const auto& p:parts){
        for(int y=-1;y<=static_cast<int>(p.image.height);++y)for(int x=-1;x<=static_cast<int>(p.image.width);++x){
            const int sx=std::clamp(x,0,static_cast<int>(p.image.width)-1);
            const int sy=std::clamp(y,0,static_cast<int>(p.image.height)-1);
            const auto pixel=p.image.pixels[static_cast<std::size_t>(sy)*p.image.width+sx];
            const auto dx=static_cast<std::uint32_t>(static_cast<int>(p.region.x)+x);
            const auto dy=static_cast<std::uint32_t>(static_cast<int>(p.region.y)+y);
            const auto n=(static_cast<std::size_t>(dy)*scene.textureWidth+dx)*4;
            scene.rgba[n]=static_cast<std::uint8_t>(pixel>>16);
            scene.rgba[n+1]=static_cast<std::uint8_t>(pixel>>8);
            scene.rgba[n+2]=static_cast<std::uint8_t>(pixel);
            scene.rgba[n+3]=static_cast<std::uint8_t>(pixel>>24);
        }
    }
}
const Region& FindRegion(const std::vector<TexturePart>& parts,std::uint16_t id){
    for(const auto& part:parts)if(part.id==id)return part.region;
    throw std::runtime_error("Missing scene texture "+std::to_string(id));
}

std::array<float,4> ScrollRegion(const Region& part,const SceneData& scene){
    const auto origin=UV(part,0,0,scene);
    return {static_cast<float>(part.width)/scene.textureWidth,
            static_cast<float>(part.height)/scene.textureHeight,origin[0],origin[1]};
}
void CheckAppend(const SceneData& scene,std::size_t vertices,std::size_t indices){
    constexpr std::size_t kMaxVertices=10000000,kMaxIndices=30000000;
    if(vertices>kMaxVertices-scene.vertices.size()||indices>kMaxIndices-scene.indices.size())
        throw std::runtime_error("Level scene exceeds its geometry limit.");
}
void AppendTerrain(const TerrainMesh& mesh,const Region& region,SceneData& scene){
    CheckAppend(scene,mesh.vertices.size(),mesh.indices.size());
    const auto base=static_cast<std::uint32_t>(scene.vertices.size());
    for(const auto& vertex:mesh.vertices)scene.vertices.push_back({vertex.position,UV(region,vertex.uv[0],vertex.uv[1],scene),{1,1,1,1}});
    for(auto index:mesh.indices){if(index>=mesh.vertices.size())throw std::runtime_error("Invalid terrain index.");scene.indices.push_back(base+index);}
}
void AppendModel(const RenderModel& model,const std::array<float,3>& pos,float yaw,float modelScale,SceneData& scene){
    CheckAppend(scene,model.vertices.size(),model.indices.size());
    const auto base=static_cast<std::uint32_t>(scene.vertices.size());
    const float c=std::cos(yaw),s=std::sin(yaw);
    const std::array<float,2> white{{(scene.textureWidth-2.0f)/scene.textureWidth,0.5f/scene.textureHeight}};
    for(const auto& v:model.vertices){
        const float px=v.position[0]*20*modelScale,py=v.position[2]*20*modelScale,pz=-v.position[1]*20*modelScale;
        const float nx=v.normal[0]*c-v.normal[1]*s,ny=v.normal[2],nz=-v.normal[0]*s-v.normal[1]*c;
        const std::array<float,4> color{{v.diffuse[0],v.diffuse[1],v.diffuse[2],v.diffuse[3]}};
        const std::array<float,3> normal{{nx,ny,nz}};
        scene.vertices.push_back({{pos[0]+c*px+s*pz,pos[1]+py,pos[2]-s*px+c*pz},white,color,normal,v.emissive});
    }
    for(auto index:model.indices){if(index>=model.vertices.size())throw std::runtime_error("Invalid model index.");scene.indices.push_back(base+index);}
}
bool FenceCell(char c){return c=='/'||c=='v'||c=='w';}
int FenceType(const LevelData& level,int x,int z){
    const auto cell=[&](int a,int b){return a<0||a>=5||b<0||b>=level.Rows()?'\0':level.cells[static_cast<std::size_t>(b)*5+a].object;};
    const bool left=FenceCell(cell(x-1,z)),right=FenceCell(cell(x+1,z)),back=FenceCell(cell(x,z+1)),front=FenceCell(cell(x,z-1));
    if(left&&!right&&!back&&front)return 2;
    if(left&&!right&&back&&!front)return 3;
    if(!left&&right&&!back&&front)return 4;
    if(!left&&right&&back&&!front)return 5;
    if(left&&right&&!back&&front)return 6;
    if(left&&!right&&back&&front)return 7;
    if(!left&&right&&back&&front)return 8;
    if(left&&right&&back&&!front)return 9;
    if((left||right)&&!back&&!front)return 0;
    if(!left&&!right&&(back||front))return 1;
    return -1;
}
struct ObjectModel {std::uint16_t id=0;float yaw=0,scale=1,offsetY=0;bool setWaterHeight=false;};
bool DynamicEnemy(char c){return c=='a'||c=='b'||c=='c'||c=='d'||c=='e'||c=='f'||c=='g'||c=='h'||c=='i'||c=='j'||c=='k'||c=='m'||c=='o'||c=='p'||c=='q'||c=='r'||c=='s'||c=='t'||c=='u'||c=='v'||c=='w'||c=='x'||c=='y'||c=='z'||(c>='0'&&c<='5');}
ObjectModel ModelForObject(const LevelData& level,const LevelObject& o){
    switch(o.type){
    case '*':return {0x186,kPi/2};case '+':return {0x18b,kPi/2};
    case 'H':return {0x18c,kPi};case 'I':return {0x18c,0};case 'J':return {0x18c,kPi/2};
    case 'M':return {0x1d4,0};case 'N':return {0x1d5,0};case 'O':return {0x1f6,0};
    case 'P':{
        const int x=static_cast<int>((o.position[0]-20.0f)/40.0f);
        const int z=static_cast<int>((o.position[2]-20.0f)/40.0f);
        const bool underwater=o.position[2]<0.0f||level.Height(x,z)<0;
        const bool underwaterModel=underwater&&level.world!=2;
        const auto id=static_cast<std::uint16_t>(
            underwaterModel?0x1ef:(level.world==2?0x292:0x170));
        return {id,0,1,0,underwater};
    }
    case 'Q':return {0x1db,0};case 'R':return {0x197,0};case 'S':return {0x1ab,kPi/2};
    case 'T':return {0x1d6,-kPi/2};case 'U':return {0x1d7,-kPi/2};
    case 'a':return {0x16f,0};case 'b':return {0x171,0,1,5};case 'c':return {0x162,0};
    case 'd':return {0x1a7,0};case 'e':return {0x1b0,0,0.9f};case 'f':return {0x1ad,0};
    case 'g':return {0x1de,0,0.8f,80};case 'h':return {0x25d,0};
    case 'o':case 'p':return {0x18a,0,1,-40.5f};
    case '/':{
        const int x=static_cast<int>((o.position[0]-20)/40),z=static_cast<int>((o.position[2]-20)/40);
        const int type=FenceType(level,x,z);
        constexpr std::uint16_t ids[]={0x1d9,0x1d9,0x1d8,0x1d8,0x1d8,0x1d8,0x205,0x205,0x205,0x205};
        constexpr float yaw[]={0,-kPi/2,kPi/2,kPi,0,-kPi/2,0,kPi/2,-kPi/2,kPi};
        return type>=0?ObjectModel{ids[type],yaw[type]}:ObjectModel{};
    }
    default:return {};
    }
}
void AppendWater(const LevelData& level,const Region& water,float height,float alpha,
                 float uPerFrame,float vPerFrame,bool additive,SceneData& scene){
    const auto count=static_cast<std::size_t>(level.Rows())*5;
    CheckAppend(scene,count*4,count*6);
    SceneScrollLayer layer;
    layer.firstIndex=static_cast<std::uint32_t>(scene.indices.size());
    layer.indexCount=static_cast<std::uint32_t>(count*6);
    layer.uvRegion=ScrollRegion(water,scene);
    layer.uPerFrame=uPerFrame;layer.vPerFrame=vPerFrame;layer.alpha=alpha;
    layer.blend=additive?LayerBlend::Additive:LayerBlend::Alpha;
    for(int z=0;z<level.Rows();z++)for(int x=0;x<5;x++){
        const float x0=x*40.0f,x1=x0+40,z0=z*40.0f,z1=z0+40;
        const auto base=static_cast<std::uint32_t>(scene.vertices.size());
        scene.vertices.push_back({{x0,height,z1},{0,0},{1,1,1,1}});
        scene.vertices.push_back({{x1,height,z1},{1,0},{1,1,1,1}});
        scene.vertices.push_back({{x0,height,z0},{0,1},{1,1,1,1}});
        scene.vertices.push_back({{x1,height,z0},{1,1},{1,1,1,1}});
        for(auto i:{0u,1u,3u,0u,3u,2u})scene.indices.push_back(base+i);
    }
    scene.scrollLayers.push_back(layer);
}
void AppendSprite(const Region& texture,SceneData& scene,float u0=0,float v0=0,float u1=1,float v1=1){
    CheckAppend(scene,4,6);const auto base=static_cast<std::uint32_t>(scene.vertices.size());
    constexpr float sy=0.573576436f,cy=0.819152044f;
    scene.vertices.push_back({{-0.5f*sy,0.5f*cy,-0.5f},UV(texture,u0,v0,scene),{1,1,1,1}});
    scene.vertices.push_back({{-0.5f*sy,0.5f*cy,0.5f},UV(texture,u1,v0,scene),{1,1,1,1}});
    scene.vertices.push_back({{0.5f*sy,-0.5f*cy,-0.5f},UV(texture,u0,v1,scene),{1,1,1,1}});
    scene.vertices.push_back({{0.5f*sy,-0.5f*cy,0.5f},UV(texture,u1,v1,scene),{1,1,1,1}});
    for(auto i:{0u,1u,3u,0u,3u,2u})scene.indices.push_back(base+i);
}
void AppendFloorSprite(const Region& texture,SceneData& scene){
    CheckAppend(scene,4,6);const auto base=static_cast<std::uint32_t>(scene.vertices.size());
    scene.vertices.push_back({{-0.5f,0,-0.5f},UV(texture,0,0,scene),{1,1,1,1}});
    scene.vertices.push_back({{ 0.5f,0,-0.5f},UV(texture,1,0,scene),{1,1,1,1}});
    scene.vertices.push_back({{-0.5f,0, 0.5f},UV(texture,0,1,scene),{1,1,1,1}});
    scene.vertices.push_back({{ 0.5f,0, 0.5f},UV(texture,1,1,scene),{1,1,1,1}});
    for(auto i:{0u,1u,3u,0u,3u,2u})scene.indices.push_back(base+i);
}
void AppendShopSign(const Region& texture,const std::array<float,3>& p,SceneData& scene){
    CheckAppend(scene,4,6);const auto base=static_cast<std::uint32_t>(scene.vertices.size());
    const float x=p[0]+56.05f,y=p[1]+127.4f,z=p[2];
    // Original 84 x 36.96 sign, mounted on the shop's +X wall.
    scene.vertices.push_back({{x,y+18.48f,z-42},UV(texture,0,0,scene),{1,1,1,1}});
    scene.vertices.push_back({{x,y+18.48f,z+42},UV(texture,1,0,scene),{1,1,1,1}});
    scene.vertices.push_back({{x,y-18.48f,z-42},UV(texture,0,1,scene),{1,1,1,1}});
    scene.vertices.push_back({{x,y-18.48f,z+42},UV(texture,1,1,scene),{1,1,1,1}});
    for(auto i:{0u,1u,3u,0u,3u,2u})scene.indices.push_back(base+i);
}
void AppendHudSprite(const Region& texture,std::uint32_t width,std::uint32_t height,
                    int frames,int frame,SceneData& scene){
    const float top=static_cast<float>(frame)/frames,bottom=static_cast<float>(frame+1)/frames;
    const auto base=static_cast<std::uint32_t>(scene.vertices.size());CheckAppend(scene,4,6);
    scene.vertices.push_back({{0,0,0},UV(texture,0,top,scene),{1,1,1,1}});
    scene.vertices.push_back({{static_cast<float>(width),0,0},UV(texture,1,top,scene),{1,1,1,1}});
    scene.vertices.push_back({{0,static_cast<float>(height)/frames,0},UV(texture,0,bottom,scene),{1,1,1,1}});
    scene.vertices.push_back({{static_cast<float>(width),static_cast<float>(height)/frames,0},UV(texture,1,bottom,scene),{1,1,1,1}});
    for(auto i:{0u,1u,3u,0u,3u,2u})scene.indices.push_back(base+i);
}
} // namespace

bool BuildLevelScene(const LevelData& source,bool singlePlayer,const SceneBitmapLoader& loadBitmap,
                     const SceneModelLoader& loadModel,SceneData& result,std::string& error,
                     const std::array<SceneBitmap,4>* playerLabels,
                     const std::array<SceneBitmap,4>* wandLabels,
                     const std::array<SceneBitmap,34>* pauseMenuLabels){
    try{
        if(!loadBitmap||!loadModel)throw std::runtime_error("Missing scene resource loader.");
        auto level=source;LevelGeometry geometry;
        if(!BuildLevelGeometry(level,geometry,error))return false;
        std::vector<TexturePart> textures;
        auto addTexture=[&](std::uint16_t id){
            for(const auto& t:textures)if(t.id==id)return;
            textures.push_back(LoadTexture(loadBitmap,id,IsHudResource(id)));
        };
        addTexture(geometry.main.texture);addTexture(geometry.underground.texture);addTexture(geometry.goal.texture);
        const auto waterId=static_cast<std::uint16_t>(level.world==2?0x28f:0x18e);
        const auto waterOverlayId=static_cast<std::uint16_t>(level.world==2?0x290:0x1a6);
        if(level.hasWater){addTexture(waterId);addTexture(waterOverlayId);}
        for(auto id:{0x0a3,0x15c,0x184,0x15d,0x185,0x187,0x188,0x18f,0x190,0x192,0x194,0x195,0x198,0x1a5,0x294,0x295})addTexture(static_cast<std::uint16_t>(id));
        for(const auto id:kHudResources)addTexture(id);
        if(std::any_of(geometry.objects.begin(),geometry.objects.end(),[](const auto& o){return o.type=='S';}))
            addTexture(0x1ac);
        addTexture(kPauseAtlasId);
        if(playerLabels)for(unsigned i=0;i<playerLabels->size();++i){
            const auto id=kPlayerCharacterLabelIds[i];
            textures.push_back(LoadTexture([&](std::uint16_t){return (*playerLabels)[i];},id,false));
        }
        if(wandLabels)for(unsigned i=0;i<wandLabels->size();++i){
            const auto id=kPlayerWandLabelIds[i];
            textures.push_back(LoadTexture([&](std::uint16_t){return (*wandLabels)[i];},id,false));
        }
        if(pauseMenuLabels)for(unsigned i=0;i<pauseMenuLabels->size();++i){
            const auto id=kPauseMenuLabelIds[i];
            textures.push_back(LoadTexture([&](std::uint16_t){return (*pauseMenuLabels)[i];},id,false));
        }
        SceneData built;built.rows=level.Rows();CopyAtlas(textures,built);
        const auto region=[&](std::uint16_t id)->const Region&{return FindRegion(textures,id);};
        AppendTerrain(geometry.main,region(geometry.main.texture),built);
        AppendTerrain(geometry.underground,region(geometry.underground.texture),built);
        AppendTerrain(geometry.goal,region(geometry.goal.texture),built);
        std::unordered_map<std::uint16_t,RenderModel> models;
        auto model=[&](std::uint16_t id)->const RenderModel&{
            auto it=models.find(id);if(it==models.end())it=models.emplace(id,loadModel(id)).first;
            if(it->second.vertices.empty()||it->second.indices.empty())throw std::runtime_error("Empty model "+std::to_string(id));
            return it->second;
        };
        for(const auto& object:geometry.objects){
            if(DynamicEnemy(object.type)||object.type=='H'||object.type=='I'||object.type=='J')continue;
            const auto shape=ModelForObject(level,object);
            if(!shape.id)continue;
            auto pos=object.position;pos[1]=shape.setWaterHeight?-38.0f:pos[1]+shape.offsetY;
            AppendModel(model(shape.id),pos,shape.yaw,shape.scale,built);
            if(object.type=='S')AppendShopSign(region(0x1ac),pos,built);
        }
        for(int z=0;z<level.Rows();z++)if(level.walls[static_cast<std::size_t>(z)]=='C')
            AppendModel(model(0x1f8),{19.8f,175.0f,z*40.0f+20.0f},kPi/2,1,built);
        built.opaqueIndexCount=static_cast<std::uint32_t>(built.indices.size());
        std::unordered_set<std::uint16_t> dynamicIds;
        const auto actorModel=[&](std::uint16_t id){
            if(!dynamicIds.insert(id).second)return;
            const auto first=static_cast<std::uint32_t>(built.indices.size());
            AppendModel(model(id),{0,0,0},0,1,built);
            built.dynamicMeshes.push_back({id,first,static_cast<std::uint32_t>(built.indices.size())-first});
        };
        for(auto id:{0x163,0x164,0x165,0x166,0x167})actorModel(static_cast<std::uint16_t>(id));
        if(!singlePlayer)for(auto id:{0x168,0x169,0x16a,0x16b,0x16c})actorModel(static_cast<std::uint16_t>(id));
        for(unsigned player=0;player<(singlePlayer?1u:2u);++player)
            for(unsigned pose=0;pose<kOriginalPlayerWands.size();++pose)actorModel(PlayerWandResource(player,pose));
        // Rolling cannon shots are created at runtime rather than referenced
        // by the map's static object list.
        if(level.world<=1)actorModel(0x1f2);
        actorModel(0x180);actorModel(0x2ac);
        const auto addModels=[&](std::initializer_list<int> ids){for(auto id:ids)actorModel(static_cast<std::uint16_t>(id));};
        for(const auto& object:geometry.objects)switch(object.type){
        case 'H':case 'I':case 'J':addModels({0x18c});if(level.world<=1)addModels({0x1f2});else addModels({0x18d});break;
        case 'K':addModels({0x1f2,0x1f3,0x1f4});break;
        case 'R':addModels({0x196});break;
        // Bosses build their animated body/weapon parts at runtime, and
        // several create projectiles whose models are not present in the map.
        case '6':addModels({0x1d2,0x20a,0x20d,0x1d3,0x1d1});break;
        case '7':addModels({0x1ee,0x1ec,0x1ed,0x1f0,0x1ea});break;
        case '8':addModels({0x028d,0x0289,0x028a,0x028b});break;
        case '9':addModels({0x0298,0x0299,0x029a,0x029b,0x029c,0x029d});break;
        case 'a':addModels({0x16f,0x16e,0x16d});break;case 'b':addModels({0x171,0x174,0x173});break;
        case 'c':addModels({0x162,0x161,0x160,0x175});break;case 'd':addModels({0x1a7,0x1a8,0x1a9});break;
        case 'e':addModels({0x1b0,0x1b1,0x1b2,0x1b3});break;case 'f':addModels({0x1ad,0x1b4,0x1af});break;
        case 'g':addModels({0x1de,0x1df});break;
        case 'i':if(level.world<2)addModels({0x203,0x200,0x201,0x202});else addModels({0x2af,0x2b0,0x2b1,0x2b2});break;
        case 'k':addModels({0x17a,0x17b});break;case 'm':addModels({0x17e,0x17f});break;
        case 'h':addModels({0x25d,0x25e,0x25f});break;case 'o':case 'p':addModels({0x18a});break;
        case 'q':case 'r':case 's':addModels({0x1ca,0x1cb});break;case 't':addModels({0x1cd,0x1ce});break;case 'z':addModels({0x293});break;
        case 'j':addModels({0x1f6});break;case 'u':addModels({0x1cf});break;
        case 'v':case 'w':addModels({0x1dc});break;case 'x':case 'y':addModels({0x1f1});break;
        case '0':addModels({0x1e5,0x1e6,0x1e7});break;case '1':addModels({0x1e1,0x1e2,0x1e3});break;
        case '2':addModels({0x285,0x286,0x287});break;case '3':addModels({0x2b8,0x2b7,0x2b6});break;
        case '4':addModels({0x2ba,0x2bb,0x2bc,0x2bd});break;case '5':addModels({0x2c2,0x2c0,0x2c1});break;
        case '$':break;
        case 'A':addModels({0x181,0x182});break;case 'B':addModels({0x275,0x274});break;
        case 'C':case 'D':case 'E':case 'F':case 'G':addModels({0x183});break;
        default:break;
        }
        for(auto id:{0x15c,0x184,0x15d,0x185,0x187,0x188,0x194,0x195,0x198,0x294}){
            const auto first=static_cast<std::uint32_t>(built.indices.size());AppendSprite(region(static_cast<std::uint16_t>(id)),built);
            built.dynamicMeshes.push_back({ParticleResource(static_cast<std::uint16_t>(id)),first,6,true,false});
        }
        for (const std::uint16_t id : {0x0a3, 0x1a5, 0x295}) {
            const auto first = static_cast<std::uint32_t>(built.indices.size());
            AppendFloorSprite(region(id), built);
            built.dynamicMeshes.push_back({ParticleResource(id), first, 6, true, false});
        }
        {
            const auto first=static_cast<std::uint32_t>(built.indices.size());AppendSprite(region(0x18f),built);
            built.dynamicMeshes.push_back({ParticleResource(0x18f),first,6,true,false});
        }
        for(const auto id:{0x194,0x195}){
            const auto& sprite=region(static_cast<std::uint16_t>(id));
            for(int tile=0;tile<9;++tile){
                const float u0=static_cast<float>(tile%3)/3.0f,u1=static_cast<float>(tile%3+1)/3.0f;
                const float v0=static_cast<float>(tile/3)/3.0f,v1=static_cast<float>(tile/3+1)/3.0f;
                const auto first=static_cast<std::uint32_t>(built.indices.size());AppendSprite(sprite,built,u0,v0,u1,v1);
                built.dynamicMeshes.push_back({ParticleResource(static_cast<std::uint16_t>(id),static_cast<std::uint16_t>(tile+1)),first,6,true,false});
            }
        }
        for(const auto id:{0x190,0x192}){
            const auto& sprite=region(static_cast<std::uint16_t>(id));
            for(int frame=0;frame<16;++frame){
                const float u0=static_cast<float>(frame%4)/4.0f,u1=static_cast<float>(frame%4+1)/4.0f;
                const float v0=static_cast<float>(frame/4)/4.0f,v1=static_cast<float>(frame/4+1)/4.0f;
                const auto first=static_cast<std::uint32_t>(built.indices.size());AppendSprite(sprite,built,u0,v0,u1,v1);
                built.dynamicMeshes.push_back({ParticleResource(static_cast<std::uint16_t>(id),static_cast<std::uint16_t>(frame)),first,6,true,false});
            }
        }
        for(const auto id:kHudResources){
            const auto& sprite=region(id);const auto dimensions=built.bitmapSizes.at(id);const int frames=HudFrameCount(id);
            for(int frame=0;frame<frames;++frame){
                const auto first=static_cast<std::uint32_t>(built.indices.size());
                AppendHudSprite(sprite,dimensions[0],dimensions[1],frames,frame,built);
                built.dynamicMeshes.push_back({HudResource(id,static_cast<std::uint16_t>(frame)),first,6,false,true});
            }
        }
        const auto& pause=region(kPauseAtlasId);
        if(pause.width!=kPauseAtlasWidth||pause.height!=kPauseAtlasHeight)
            throw std::runtime_error("Incorrect pause menu atlas dimensions.");
        for(unsigned i=0;i<kPauseSprites.size();++i){
            const auto& sprite=kPauseSprites[i];
            const Region frame{pause.x+sprite.x,pause.y+sprite.y,sprite.width,sprite.height};
            const auto first=static_cast<std::uint32_t>(built.indices.size());
            AppendHudSprite(frame,frame.width/kPausePixelScale,frame.height/kPausePixelScale,1,0,built);
            built.dynamicMeshes.push_back({PauseResource(static_cast<PauseSprite>(i)),first,6,false,true});
        }
        if(playerLabels)for(const auto id:kPlayerCharacterLabelIds){
            const auto& sprite=region(id);
            const auto dimensions=built.bitmapSizes.at(id);
            const auto first=static_cast<std::uint32_t>(built.indices.size());
            AppendHudSprite(sprite,dimensions[0],dimensions[1],1,0,built);
            built.dynamicMeshes.push_back({HudResource(id),first,6,false,true});
        }
        if(wandLabels)for(const auto id:kPlayerWandLabelIds){
            const auto& sprite=region(id);
            const auto dimensions=built.bitmapSizes.at(id);
            const auto first=static_cast<std::uint32_t>(built.indices.size());
            AppendHudSprite(sprite,dimensions[0],dimensions[1],1,0,built);
            built.dynamicMeshes.push_back({HudResource(id),first,6,false,true});
        }
        if(pauseMenuLabels)for(const auto id:kPauseMenuLabelIds){
            const auto& sprite=region(id);
            const auto dimensions=built.bitmapSizes.at(id);
            const auto first=static_cast<std::uint32_t>(built.indices.size());
            AppendHudSprite(sprite,dimensions[0],dimensions[1],1,0,built);
            built.dynamicMeshes.push_back({HudResource(id),first,6,false,true});
        }
        built.dynamicIndexCount=static_cast<std::uint32_t>(built.indices.size())-built.opaqueIndexCount;
        if(level.hasWater){
            AppendWater(level,region(waterOverlayId),-39.0f,0.6f,0.0003f,0.0007f,true,built);
            AppendWater(level,region(waterId),-38.0f,0.4f,0.0006f,0.0014f,false,built);
        }
        built.scrollIndexCount=static_cast<std::uint32_t>(built.indices.size())-built.opaqueIndexCount-built.dynamicIndexCount;
        result=std::move(built);error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}

bool BuildEndingScene(const SceneBitmapLoader& loadBitmap,const SceneModelLoader& loadModel,
                      SceneData& result,std::string& error){
    try{
        if(!loadBitmap||!loadModel)throw std::runtime_error("Missing ending resource loader.");
        constexpr std::uint16_t sprites[]={0x2ca,0x2cb,0x2cc,0x2cd,0x2ce,0x2cf,kWipeBitmap,0x0bf,0x0bb};
        std::vector<TexturePart> textures;
        for(const std::uint16_t id:{0x2c7,0x2c8,0x0a3})textures.push_back(LoadTexture(loadBitmap,id,false));
        for(const auto id:sprites){
            const bool colorKey=(id>=0x2cc&&id<=0x2ce)||IsHudResource(id);
            textures.push_back(LoadTexture(loadBitmap,id,colorKey));
        }
        SceneData built;
        built.fitMenuViewport=true;
        CopyAtlas(textures,built);
        const auto region=[&](std::uint16_t id)->const Region&{return FindRegion(textures,id);};
        for(const auto id:std::array<std::uint16_t,8>{{0x163,0x164,0x165,0x168,0x169,0x16a,PlayerWandResource(0,0),PlayerWandResource(1,0)}}){
            const auto model=loadModel(id);
            if(model.vertices.empty()||model.indices.empty())
                throw std::runtime_error("Empty ending model "+std::to_string(id));
            const auto first=static_cast<std::uint32_t>(built.indices.size());
            AppendModel(model,{0,0,0},0,1,built);
            built.dynamicMeshes.push_back({id,first,static_cast<std::uint32_t>(built.indices.size())-first});
        }
        built.dynamicMeshes.push_back({ParticleResource(0x0a3),static_cast<std::uint32_t>(built.indices.size()),6,true});
        AppendFloorSprite(region(0x0a3),built);
        for(const auto id:sprites){
            const auto [width,height]=built.bitmapSizes.at(id);
            const int frames=HudFrameCount(id);
            for(int frame=0;frame<frames;++frame){
                const auto first=static_cast<std::uint32_t>(built.indices.size());
                AppendHudSprite(region(id),width,height,frames,frame,built);
                built.dynamicMeshes.push_back({HudResource(id,static_cast<std::uint16_t>(frame)),first,6,false,true});
            }
        }
        built.dynamicIndexCount=static_cast<std::uint32_t>(built.indices.size());

        // XEndingObject, 0x004688a0 and 0x0046a010. The original corridor
        // spans 200 x 12800 units. Both walls use rotated copies of that quad.
        const auto corridorQuad=[&](std::uint16_t id,const std::array<std::array<float,3>,4>& positions,
                                    float u,float v,float scrollU,float scrollV){
            const auto base=static_cast<std::uint32_t>(built.vertices.size());
            const auto first=static_cast<std::uint32_t>(built.indices.size());
            const std::array<float,2> uv[]={{0,0},{u,0},{0,v},{u,v}};
            for(int i=0;i<4;++i)built.vertices.push_back({positions[i],uv[i],{1,1,1,1}});
            for(const auto index:{0u,1u,3u,0u,3u,2u})built.indices.push_back(base+index);
            built.scrollLayers.push_back({first,6,ScrollRegion(region(id),built),scrollU,scrollV});
        };
        constexpr float end=6400.0f,scroll=0.008f;
        corridorQuad(0x2c8,{{{-100,-50,end},{100,-50,end},{-100,-50,-end},{100,-50,-end}}},
                     5,320,0,scroll);
        corridorQuad(0x2c7,{{{-99,150,-end},{-99,150,end},{-99,-50,-end},{-99,-50,end}}},
                     320,1,-scroll,0);
        corridorQuad(0x2c7,{{{99,150,end},{99,150,-end},{99,-50,end},{99,-50,-end}}},
                     320,1,scroll,0);
        built.scrollIndexCount=static_cast<std::uint32_t>(built.indices.size())-built.dynamicIndexCount;
        result=std::move(built);
        error.clear();
        return true;
    }catch(const std::exception& e){error=e.what();return false;}
}

bool EndingSequence::Advance(int ticks,bool dismiss){
    ticks_+=ticks;
    if(closingTicks_>=0){
        closingTicks_+=ticks;
        return false;
    }
    if(creditTicks_==kWaitForInput&&dismiss){
        closingTicks_=0;
        return true;
    }
    creditTicks_=(std::min)(creditTicks_+ticks,kWaitForInput);
    return false;
}

void EndingSequence::BuildDraws(std::vector<SceneDraw>& draws,int fps) const{
    draws.clear();
    constexpr std::uint16_t walk[2][4]={{0x163,0x164,0x163,0x165},{0x168,0x169,0x168,0x16a}};
    const auto frame=ticks_?((ticks_-1)/9+1)%4:0;
    for(int hero=0;hero<2;++hero){
        const std::array<float,3> position{hero==0?-40.0f:40.0f,-50.0f,-280.0f};
        draws.push_back({PlayerWandResource(static_cast<unsigned>(hero),0),position,kPi});
        draws.push_back({walk[hero][frame],position,kPi});
        SceneDraw shadow{ParticleResource(0x0a3),position};
        shadow.position[1]+=0.2f;
        shadow.scaleX=shadow.scaleZ=40.0f;
        draws.push_back(shadow);
    }
    const auto sprite=[&](std::uint16_t id,int frameNo,int x,int y){
        SceneDraw draw{};
        draw.resource=HudResource(id,static_cast<std::uint16_t>(frameNo));
        draw.position={static_cast<float>(x),static_cast<float>(y),0};
        draw.screenSpace=true;
        draws.push_back(draw);
    };
    const int filmOffset=static_cast<int>((ticks_/4)%80);
    for(int i=0;i<9;++i){
        const int x=i*80-filmOffset;
        sprite(0x2cb,0,x,0);
        sprite(0x2ca,0,x,360);
    }

    const int creditTime=creditTicks_-kFirstCard;
    if(creditTime>=0){
        const int index=creditTime/kCardTime,elapsed=creditTime%kCardTime;
        const auto id=static_cast<std::uint16_t>(0x2cc+index);
        const auto [width,height]=bitmaps_.at(id);
        int center=820;
        if(elapsed>=kCardWait+kCardSlide+kCardHold){
            center=320-500*(elapsed-kCardWait-kCardSlide-kCardHold)/kCardSlide;
        }else if(elapsed>=kCardWait+kCardSlide){
            center=320;
        }else if(elapsed>=kCardWait){
            center=820-500*(elapsed-kCardWait)/kCardSlide;
        }
        sprite(id,0,center-static_cast<int>(width)/2,240-static_cast<int>(height)/2);
    }
    if(fps>=0){
        const int step=static_cast<int>(bitmaps_.at(0x0bb)[0])/3;
        const auto [labelWidth,labelHeight]=bitmaps_.at(0x0bf);
        const auto position=PlaceFps(static_cast<int>(labelWidth),static_cast<int>(labelHeight),step);
        sprite(0x0bf,0,position.labelX,position.y);
        int x=position.numberX;
        for(int place:{100,10,1}){
            sprite(0x0bb,(std::min)(999,fps)/place%10,x,position.y);
            x+=step;
        }
    }
    if(ticks_<kWipeTicks)AppendSceneWipe(draws,static_cast<int>(ticks_),true);
    else if(closingTicks_>=0)AppendSceneWipe(draws,closingTicks_,false);
}

std::array<float,16> EndingCameraMatrix(){
    // XCamera::ResetForEnding: (0,0,-500) looking at (0,-60,0).
    const float length=std::sqrt(500.0f*500.0f+60.0f*60.0f);
    const float sine=60.0f/length,cosine=500.0f/length;
    constexpr float vertical=2.41421356237f,depth=1000.0f/990.0f;
    return {{vertical*0.75f,0,0,0,
             0,-vertical*cosine,-depth*sine,-sine,
             0,-vertical*sine,depth*cosine,cosine,
             0,-vertical*sine*500.0f,depth*(500.0f*cosine-10.0f),500.0f*cosine}};
}

std::array<float,16> LevelCameraMatrix(float lookAtZ,std::uint32_t width,std::uint32_t height,float lookAtY){
    // The recovered camera starts at 35 degrees and distance 340, looking
    // towards (140,120,z).  Matrices are column-major for GLSL/Vulkan.
    const float angle=0.6108652353286743f,dist=340.0f;
    const std::array<float,3> eye{{140+std::cos(angle)*dist,120+std::sin(angle)*dist,lookAtZ}};
    const float forwardY=lookAtY-eye[1];
    const float forwardLength=std::sqrt(std::cos(angle)*std::cos(angle)*dist*dist+forwardY*forwardY);
    const std::array<float,3> forward{{-std::cos(angle)*dist/forwardLength,forwardY/forwardLength,0}};
    const std::array<float,3> up{{forward[1],-forward[0],0}};
    const std::array<float,3> right{{0,0,1}};
    const auto dot=[&](const auto& v){return v[0]*eye[0]+v[1]*eye[1]+v[2]*eye[2];};
    const float vs=2.41421356237f;
    const float aspect=height?static_cast<float>(width)/height:4.0f/3.0f;
    const float hs=aspect>0?vs/aspect:vs*0.75f;
    constexpr float nearPlane=10.0f,farPlane=1000.0f,depth=farPlane/(farPlane-nearPlane);
    std::array<float,16> m{};
    for(int i=0;i<3;i++){m[i*4]=hs*right[i];m[i*4+1]=-vs*up[i];m[i*4+2]=depth*forward[i];m[i*4+3]=forward[i];}
    m[12]=-hs*dot(right);m[13]=vs*dot(up);m[14]=-depth*(dot(forward)+nearPlane);m[15]=-dot(forward);
    return m;
}
} // namespace magebros::vulkan
