#include "../player_wand_resources.hpp"
#include "ending_scene.hpp"
#include "bitmap_assets.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
using namespace magebros::vulkan;

bool CheckDisplayLayout() {
 const auto wide=FitRectangle(kMenuSize,{1920,1080});
 const auto tall=FitRectangle(kMenuSize,{1280,1024});
 const auto original=FitRectangle(kMenuSize,kMenuSize);
 if(wide.x!=240||wide.y!=0||wide.size!=PixelSize{1440,1080}||
    tall.x!=0||tall.y!=32||tall.size!=PixelSize{1280,960}||
    original.x!=0||original.y!=0||original.size!=kMenuSize)return false;
 for(const PixelSize output: {PixelSize{640,480},PixelSize{960,540},PixelSize{1280,800},
                              PixelSize{1280,1024},PixelSize{1920,1080},PixelSize{3440,1440}}) {
  const auto near=[](float a,float b){return std::fabs(a-b)<0.001f;};
  const auto right=HudProjection(output,HudAnchor::TopRight);
  const auto left=HudProjection(output,HudAnchor::TopLeft);
  const auto bottom=HudProjection(output,HudAnchor::BottomRight);
  if(!near(right[0]*output.width,right[5]*output.height)||
     !near(right[12]+640.0f*right[0],1.0f)||!near(right[13],-1.0f)||
     !near(left[12],-1.0f)||!near(left[13],-1.0f)||
     !near(bottom[13]+480.0f*bottom[5],1.0f))return false;
 }
 return true;
}

void CheckLevelTransitions(){
 for(const auto outcome:{LevelOutcome::Cleared,LevelOutcome::Lost}){
  LevelTransition transition;
  std::vector<SceneDraw> strips;
  transition.AppendDraws(strips);
  assert(!transition.Simulating()&&strips.size()==30&&strips.back().position[1]==464);
  assert(strips.front().resource==HudResource(kWipeBitmap)&&strips.front().scaleY==0.25f);
  for(int i=0;i<kWipeTicks;++i)transition.Advance(false,false);
  strips.clear();transition.AppendDraws(strips);
  assert(transition.Simulating()&&strips.empty());
  transition.Advance(outcome==LevelOutcome::Cleared,outcome==LevelOutcome::Lost);
  assert(transition.Outcome()==outcome&&!transition.Ready());
  const int wait=outcome==LevelOutcome::Cleared?201:301;
  for(int i=0;i<wait;++i)transition.Advance(false,false);
  assert(!transition.Simulating()&&!transition.Ready());
  for(int i=0;i<84;++i)transition.Advance(false,false);
  transition.AppendDraws(strips);
  assert(!transition.Ready()&&strips.size()>1&&strips.size()<30);
  assert(strips[0].scaleY==0.25f&&strips[1].scaleY<strips[0].scaleY);
  for(int i=84;i<kWipeTicks;++i)transition.Advance(false,false);
  assert(transition.Ready());
 }
 assert(DestinationAfterLevel(LevelOutcome::Cleared,3,8)==LevelDestination::NextLevel);
 assert(DestinationAfterLevel(LevelOutcome::Cleared,2,9)==LevelDestination::Map);
 assert(DestinationAfterLevel(LevelOutcome::Cleared,3,9)==LevelDestination::Ending);
 assert(DestinationAfterLevel(LevelOutcome::Lost,3,9)==LevelDestination::Map);
}

void CheckEnding(const SceneBitmapLoader& bitmap,const SceneModelLoader& model){
 SceneData scene;std::string error;
 if(!BuildEndingScene(bitmap,model,scene,error))throw std::runtime_error(error);
 assert(scene.fitMenuViewport&&scene.scrollLayers.size()==3&&scene.scrollIndexCount==18);
 assert(scene.scrollLayers[0].vPerFrame==0.008f);
 assert(scene.scrollLayers[1].uPerFrame==-0.008f&&scene.scrollLayers[2].uPerFrame==0.008f);
 for(const auto& layer:scene.scrollLayers)assert(layer.blend==LayerBlend::Opaque&&layer.indexCount==6);
 const auto mesh=[&](std::uint16_t resource)->const SceneMeshRange&{
  const auto it=std::find_if(scene.dynamicMeshes.begin(),scene.dynamicMeshes.end(),
                             [&](const auto& m){return m.resource==resource;});
  assert(it!=scene.dynamicMeshes.end());return *it;
 };
 const auto pixel=[&](std::uint16_t id){
  const auto& uv=scene.vertices.at(scene.indices.at(mesh(HudResource(id)).firstIndex)).uv;
  const auto x=std::lround(uv[0]*scene.textureWidth),y=std::lround(uv[1]*scene.textureHeight);
  return (static_cast<std::size_t>(y)*scene.textureWidth+x)*4;
 };
 for(std::uint16_t id:{0x2cc,0x2cd,0x2ce})assert(scene.rgba.at(pixel(id)+3)==0);
 assert(scene.rgba.at(pixel(0x2cf)+3)==255);
 const auto black=bitmap(kWipeBitmap);
 assert(black.width==64&&black.height==64&&
        std::all_of(black.pixels.begin(),black.pixels.end(),[](auto p){return p==0xff000000u;}));
 const auto matrix=EndingCameraMatrix();
 assert(std::fabs(-60.0f*matrix[5]+matrix[13])<0.001f);
 const float heroDepth=-50.0f*matrix[7]-280.0f*matrix[11]+matrix[15];
 assert(heroDepth>10.0f&&heroDepth<1000.0f);

 EndingSequence ending(scene.bitmapSizes);
 std::vector<SceneDraw> draws;
 const auto rebuild=[&]{
  ending.BuildDraws(draws,60);
  for(const auto& draw:draws)assert(mesh(draw.resource).screenSpace==draw.screenSpace);
 };
 const auto find=[&](std::uint16_t resource){
  return std::find_if(draws.begin(),draws.end(),[&](const auto& draw){return draw.resource==resource;});
 };
 rebuild();
 assert(find(0x163)!=draws.end()&&find(0x168)!=draws.end());
 assert(!ending.Advance(4,true));
 rebuild();
 assert(find(0x164)!=draws.end()&&find(0x169)!=draws.end()&&find(HudResource(0x2cb))->position[0]==-1);
 assert(!ending.Advance(750,true)); // The first card has just started sliding.
 rebuild();
 assert(find(HudResource(0x2cc))->position[0]>640);
 assert(!ending.Advance(200,false));
 rebuild();
 const auto width=static_cast<int>(scene.bitmapSizes.at(0x2cc)[0]);
 assert(find(HudResource(0x2cc))->position[0]==320-width/2);
 assert(!ending.Advance(3300,true)); // Reaches the fourth card without dismissing it.
 rebuild();
 assert(find(HudResource(0x2cf))!=draws.end()&&find(HudResource(0x2cc))==draws.end());
 assert(ending.Advance(1,true)&&!ending.Finished());
 assert(!ending.Advance(kWipeTicks,true)&&ending.Finished());
}

void CheckPauseMenu(const SceneData& scene){
 PauseMenu pause;
 std::vector<SceneDraw> draws;
 const auto has=[&](PauseSprite sprite){
  return std::any_of(draws.begin(),draws.end(),[&](const auto& draw){return draw.resource==PauseResource(sprite);});
 };
 const auto render=[&](bool twoPlayers){
  draws.clear();
  pause.AppendDraws(draws,{{{3,4,true},{7,5,twoPlayers}}});
  for(const auto& draw:draws){
   const auto mesh=std::find_if(scene.dynamicMeshes.begin(),scene.dynamicMeshes.end(),
      [&](const auto& m){return m.resource==draw.resource;});
   assert(mesh!=scene.dynamicMeshes.end()&&mesh->screenSpace&&draw.screenSpace);
  }
 };
 assert(pause.Open()&&pause.Paused()&&!pause.Open());
 render(true);
 assert(draws.front().resource==HudResource(kWipeBitmap)&&draws.front().alpha==0.5f);
 assert(draws.front().anchor==HudAnchor::FullScreen&&draws.front().scaleX==10.0f&&draws.front().scaleY==7.5f);
 assert(has(PauseSprite::Player1)&&has(PauseSprite::Player2));
 assert(!has(PauseSprite::BackSelected)&&!has(PauseSprite::ReturnSelected));
 assert(has(PauseSprite::Digit3)&&has(PauseSprite::DoubleX)&&has(PauseSprite::Digit7)&&has(PauseSprite::TripleX));
 assert(!has(PauseSprite::Inactive));
 render(false);
 assert(has(PauseSprite::Inactive)&&!has(PauseSprite::Digit7)&&!has(PauseSprite::TripleX));
 assert(pause.Update(false,false,true)==PauseCommand::Resume);
 render(true);
 assert(draws.empty()&&!pause.Leaving());
 assert(pause.Open()&&pause.Update(false,true,false)==PauseCommand::Move);
 render(true);
 assert(!has(PauseSprite::BackSelected)&&!has(PauseSprite::ReturnSelected));
 assert(pause.Update(true,false,false)==PauseCommand::Resume);
 assert(pause.Open()&&pause.Update(false,true,false)==PauseCommand::Move);
 assert(pause.Update(false,false,true)==PauseCommand::Leave&&pause.Leaving()&&!pause.Paused()&&!pause.Open());
 render(true);
 assert(draws.empty());
}

// Resource IDs below were checked against the original object constructors.
// Marker meshes make it possible to check the baked world position and yaw.
void CheckSceneryModels() {
 struct Item { char type; std::uint16_t id; float yaw; };
 const Item items[]={{'M',0x1d4,0},{'N',0x1d5,0},{'O',0x1f6,0},
     {'Q',0x1db,0},{'R',0x197,0},{'S',0x1ab,1.57079637f},
     {'T',0x1d6,-1.57079637f},{'U',0x1d7,-1.57079637f},{'P',0x170,0}};
 const auto model=[](std::uint16_t id) {
     RenderModel mesh; ModelVertex v;v.diffuse={float(id)/1024.0f,0.123f,0.456f,1};
     mesh.vertices.push_back(v);v.position={1,0,0};mesh.vertices.push_back(v);
     v.position={0,0,1};mesh.vertices.push_back(v);mesh.indices={0,1,2};return mesh;
 };
 for(int world=0;world<4;++world)for(char floor:{'0','2',' '})for(auto item:items) {
     LevelData level;level.world=world;level.walls.assign(3,'-');level.cells.resize(15);
     for(auto& cell:level.cells){cell.floor='0';cell.object='-';}
     level.cells[7].floor=floor;level.cells[7].object=item.type;level.hasWater=floor==' ';
     std::uint16_t id=item.id;float y=floor=='2'?50.0f:floor==' '?-25.0f:0.0f;
     if(item.type=='P') {id=world==2?0x292:floor==' '?0x1ef:0x170;if(floor==' ')y=-38;}
     SceneData scene;std::string error;
     if(!BuildLevelScene(level,true,LoadSceneBitmapAsset,model,scene,error))throw std::runtime_error(error);
     unsigned matches=0;
     for(std::size_t n=0;n+2<scene.opaqueIndexCount;n+=3){
         const auto& v=scene.vertices[scene.indices[n]];
         if(std::fabs(v.color[1]-0.123f)>0.0001f||std::fabs(v.color[2]-0.456f)>0.0001f)continue;
         ++matches;assert(std::fabs(v.color[0]-float(id)/1024.0f)<0.0001f);
         assert(std::fabs(v.position[0]-100)<0.001f&&std::fabs(v.position[1]-y)<0.001f&&std::fabs(v.position[2]-60)<0.001f);
         const auto& v2=scene.vertices[scene.indices[n+1]];
         assert(std::fabs(v2.position[0]-(100+20*std::cos(item.yaw)))<0.001f);
         assert(std::fabs(v2.position[2]-(60-20*std::sin(item.yaw)))<0.001f);
     }
     assert(matches==1);
 }
}

int main(){
 CheckSceneryModels();
 if(!CheckDisplayLayout())return 15;
 CheckLevelTransitions();
 const auto bitmap=LoadSceneBitmapAsset;
 const auto pauseAtlas=bitmap(kPauseAtlasId);
 std::unordered_map<std::uint16_t,RenderModel> modelCache;
 auto model=[&](std::uint16_t id)->RenderModel{
  id=OriginalPlayerWand(id);
  auto found=modelCache.find(id);if(found!=modelCache.end())return found->second;
  std::ifstream input("baseline_stage1/assets/directx_models/RT_RCDATA_"+std::to_string(id)+"_0409.x",std::ios::binary);
  const std::string bytes{std::istreambuf_iterator<char>(input),{}};std::string error;Model source;RenderModel built;
  if(!ParseTextModel(bytes,source,error)||!BuildRenderModel(source,built,error))throw std::runtime_error("Model "+std::to_string(id)+": "+error);
  return modelCache.emplace(id,std::move(built)).first->second;
 };
 CheckEnding(bitmap,model);
 std::size_t vertices=0,indices=0,waters=0;
 for(int players=1;players<=2;++players)for(int w=0;w<4;w++)for(int l=0;l<10;l++){
  auto id=LevelResourceId(w,l);std::ifstream f("baseline_stage1/assets/maps_candidate/RT_RCDATA_"+std::to_string(id)+"_0409.txt",std::ios::binary);
  std::string text{std::istreambuf_iterator<char>(f),{}};LevelData level;SceneData scene;std::string err;
  if(!ParseLevel(text,w,l,level,err)||!BuildLevelScene(level,players==1,bitmap,model,scene,err)){std::cerr<<w<<' '<<l<<' '<<err<<'\n';return 1;}
  if(players==1&&w==0&&l==0)CheckPauseMenu(scene);
  bool hasShop=false;
  for(int z=0;z<level.Rows();++z)for(int x=0;x<5;++x)if(level.cells[z*5+x].object=='S'){
   hasShop=true;unsigned corners=0;
   for(const auto& v:scene.vertices)if(std::fabs(v.position[0]-(x*40+76.05f))<0.001f&&
      std::fabs(std::fabs(v.position[1]-(level.Height(x,z)*25+127.4f))-18.48f)<0.001f&&
      std::fabs(std::fabs(v.position[2]-(z*40+20))-42)<0.001f)++corners;
   assert(corners==4);
   const auto sign=std::find_if(scene.vertices.begin(),scene.vertices.end(),[&](const auto& v){
    return std::fabs(v.position[0]-(x*40+76.05f))<0.001f&&
           std::fabs(v.position[1]-(level.Height(x,z)*25+145.88f))<0.001f&&
           std::fabs(v.position[2]-(z*40-22))<0.001f;
   });
   assert(sign!=scene.vertices.end());
   const auto sx=static_cast<std::uint32_t>(std::lround(sign->uv[0]*scene.textureWidth));
   const auto sy=static_cast<std::uint32_t>(std::lround(sign->uv[1]*scene.textureHeight));
   const auto pixel=bitmap(0x1ac).pixels.front();const auto offset=(static_cast<std::size_t>(sy)*scene.textureWidth+sx)*4;
   assert(scene.rgba[offset]==((pixel>>16)&255)&&scene.rgba[offset+1]==((pixel>>8)&255)&&
          scene.rgba[offset+2]==(pixel&255)&&scene.rgba[offset+3]==255);
  }
  assert((scene.bitmapSizes.count(0x1ac)!=0)==hasShop);
  if(players==1&&w==0&&l==3){
   if(std::count_if(scene.dynamicMeshes.begin(),scene.dynamicMeshes.end(),[](const auto& m){return m.resource==0x18c;})!=1)return 13;
   auto withoutCannons=level;for(auto& cell:withoutCannons.cells)if(cell.object=='H'||cell.object=='I'||cell.object=='J')cell.object='-';
   SceneData clean;if(!BuildLevelScene(withoutCannons,true,bitmap,model,clean,err)||scene.opaqueIndexCount!=clean.opaqueIndexCount)return 14;
  }
  if(scene.opaqueIndexCount+scene.dynamicIndexCount+scene.scrollIndexCount!=scene.indices.size()||scene.rgba.size()!=scene.textureWidth*scene.textureHeight*4u)return 2;
  if(scene.textureWidth>4096||scene.textureHeight>4096)return 9;
  if(scene.dynamicMeshes.size()<(players==1?23u:28u))return 7;
  std::unordered_set<std::uint16_t> resources;
  for(const auto& m:scene.dynamicMeshes){
   if(!m.indexCount||m.firstIndex<scene.opaqueIndexCount||m.firstIndex+m.indexCount>scene.opaqueIndexCount+scene.dynamicIndexCount)return 8;
   if(!resources.insert(m.resource).second)return 16;
  }
  for(std::uint16_t id:{0x1a5,0x295}){
   const auto ring=std::find_if(scene.dynamicMeshes.begin(),scene.dynamicMeshes.end(),[&](const auto& mesh){
    return mesh.resource==ParticleResource(id);
   });
   if(ring==scene.dynamicMeshes.end()||!ring->particle||ring->indexCount!=6)return 17;
   for(std::uint32_t i=ring->firstIndex;i<ring->firstIndex+ring->indexCount;++i){
    const auto& p=scene.vertices[scene.indices.at(i)].position;
    if(p[1]!=0.0f||std::fabs(p[0])!=0.5f||std::fabs(p[2])!=0.5f)return 18;
   }
  }
  for(auto i:scene.indices)if(i>=scene.vertices.size())return 3;
  for(const auto& v:scene.vertices)for(float f:v.uv)if(!std::isfinite(f)||f<0||f>1)return 4;
  // Model materials sample this reserved white strip. A wrapped atlas row
  // must never overwrite it, even when the shop makes the first row overflow.
  for(std::uint32_t y=0;y<scene.textureHeight;++y)for(std::uint32_t x=scene.textureWidth-2;x<scene.textureWidth;++x)
   for(int c=0;c<4;++c)if(scene.rgba[(static_cast<std::size_t>(y)*scene.textureWidth+x)*4+c]!=255)return 10;
  for(const auto& mesh:scene.dynamicMeshes)if(mesh.screenSpace&&(mesh.resource&15u)==0){
   const auto id=static_cast<std::uint16_t>((mesh.resource&0x3fffu)>>4);
   unsigned pauseIndex=static_cast<unsigned>(kPauseSprites.size());
   for(unsigned i=0;i<kPauseSprites.size();++i)
    if(mesh.resource==PauseResource(static_cast<PauseSprite>(i))){pauseIndex=i;break;}
   const bool pauseSprite=pauseIndex<kPauseSprites.size();
   const auto original=pauseSprite?SceneBitmap{}:bitmap(id);
   const auto& source=pauseSprite?pauseAtlas:original;
   const auto rect=pauseSprite?kPauseSprites[pauseIndex]:PauseSpriteRect{0,0,source.width,source.height};
   const auto& corner=scene.vertices[scene.indices[mesh.firstIndex]];
   const auto x=static_cast<std::uint32_t>(std::lround(corner.uv[0]*scene.textureWidth));
   const auto y=static_cast<std::uint32_t>(std::lround(corner.uv[1]*scene.textureHeight));
   if(x+rect.width>scene.textureWidth-2||y+rect.height>scene.textureHeight)return 11;
   for(std::uint32_t sy=0;sy<rect.height;++sy)for(std::uint32_t sx=0;sx<rect.width;++sx){
    auto pixel=source.pixels[static_cast<std::size_t>(sy+rect.y)*source.width+sx+rect.x];
    if(!pauseSprite&&id!=0x218&&(pixel&0x00ffffffu)==(source.pixels.front()&0x00ffffffu))pixel&=0x00ffffffu;
    const auto at=(static_cast<std::size_t>(y+sy)*scene.textureWidth+x+sx)*4;
    if(scene.rgba[at]!=static_cast<std::uint8_t>(pixel>>16)||scene.rgba[at+1]!=static_cast<std::uint8_t>(pixel>>8)||
       scene.rgba[at+2]!=static_cast<std::uint8_t>(pixel)||scene.rgba[at+3]!=static_cast<std::uint8_t>(pixel>>24))return 12;
   }
  }
  vertices+=scene.vertices.size();indices+=scene.indices.size();waters+=scene.scrollIndexCount>0;
 }
 const auto camera=LevelCameraMatrix(160,640,480);for(auto f:camera)if(!std::isfinite(f))return 5;
 const auto projection=[&](float x,float y,float z,int i){return camera[i]*x+camera[4+i]*y+camera[8+i]*z+camera[12+i];};
 const float centerZ=projection(140,120,160,2),centerW=projection(140,120,160,3);
 if(std::fabs(projection(140,120,160,0))>0.001f||std::fabs(projection(140,120,160,1))>0.001f||centerZ<0||centerZ>centerW)return 6;
 std::cout<<"PASS: 80 scenes with original bitmaps and models; "<<vertices<<" vertices, "<<indices/3<<" triangles, "<<waters<<" water scenes; camera, HUD, pause menu and floor rings valid\n";
}
