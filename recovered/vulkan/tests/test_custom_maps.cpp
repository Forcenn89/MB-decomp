#include "../menu/map_editor.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
using namespace magebros::vulkan;
int main(){
 for(int world=0;world<4;++world)for(int level=0;level<10;++level){
  const auto path=std::string("baseline_stage1/assets/maps_candidate/RT_RCDATA_")+std::to_string(LevelResourceId(world,level))+"_0409.txt";
  std::ifstream f(path,std::ios::binary);std::string bytes{std::istreambuf_iterator<char>(f),{}};
  LevelData a,b;std::string error;assert(ParseLevel(bytes,world,level,a,error));
  assert(ParseLevel(SerializeCustomMap(a),world,level,b,error));assert(a.walls==b.walls&&a.cells.size()==b.cells.size());
  for(std::size_t i=0;i<a.cells.size();++i){assert(a.cells[i].floor==b.cells[i].floor);assert((a.cells[i].object?a.cells[i].object:'-')==b.cells[i].object);}
 }
 assert(CustomMapWorld("W1_demo.txt")==0&&CustomMapWorld("w4_demo.txt")==3&&CustomMapWorld("demo.txt")==-1);
 MapEditor e;auto find=[](const char* name){const auto& b=EditorBrushes();for(std::size_t i=0;i<b.size();++i)if(std::string(b[i].name)==name)return static_cast<int>(i);assert(false);return 0;};
 e.World(2);e.AdjustHeight(1);e.AdjustHeight(1);e.AdjustHeight(1);assert(e.map.Height(2,1)==3);
 e.selected=find("GOAL");e.Paint();int goals=0;for(const auto& c:e.map.cells)if(c.object=='#')++goals;assert(goals==1);
 e.selected=find("DRAGON BOSS");e.Paint();e.Move(1,0);e.selected=find("GENIE BOSS");e.Paint();int bosses=0;for(const auto& c:e.map.cells)if(c.object>='6'&&c.object<='9')++bosses;assert(bosses==1);
 e.AdjustHeight(1);e.Erase();assert(e.map.cells[8].object=='-'&&e.map.Height(3,1)==0);e.selected=find("PIT");e.Paint();e.Erase();assert(e.map.Height(3,1)==0);e.selected=find("BRIDGE");e.Paint();e.Erase();assert(e.map.Height(3,1)==0);e.AdjustHeight(1);assert(e.map.Height(3,1)==1);e.AdjustHeight(-1);assert(e.map.Height(3,1)==0);
 e.selected=find("WATER ROW");e.Paint();assert(e.map.hasWater&&e.map.walls[1]=='W');
 e.selected=find("PLAIN WALL ROW");e.Paint();assert(!e.map.hasWater);
 e.selected=find("ADD 16 ROWS");e.Paint();assert(e.map.Rows()==64);
 LevelData round;std::string error;assert(ParseLevel(SerializeCustomMap(e.map),2,0,round,error));assert(round.Height(2,1)==3&&round.Rows()==64);
 const auto folder=std::filesystem::temp_directory_path()/("magebros-custom-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 std::filesystem::create_directories(folder);const auto path=folder/"W3_sample.txt";
 SaveCustomMap(path,e.map);auto loaded=LoadCustomMap(path);assert(loaded.Height(2,1)==3&&loaded.Rows()==64);
 e.map.cells[7].floor='2';SaveCustomMap(path,e.map);loaded=LoadCustomMap(path);assert(loaded.Height(2,1)==2);
 const auto unicode=folder/std::filesystem::u8path(u8"W3_Тест.txt");
 SaveCustomMap(unicode,e.map);assert(LoadCustomMap(unicode).Height(2,1)==2);
 std::filesystem::remove_all(folder);
 std::cout<<"PASS: 40 original maps round-trip and editor terrain, goal, water, expansion and world names\n";
}
