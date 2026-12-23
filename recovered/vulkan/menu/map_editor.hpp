#pragma once
#include "../level/custom_map.hpp"
#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace magebros::vulkan {
struct EditorBrush { const char* name; char code; bool floor; };
inline const std::vector<EditorBrush>& EditorBrushes(){
 static const std::vector<EditorBrush> options={
 {"PIT",'.',true},{"BRIDGE",'H',true},{"WATER ROW",'\1',false},{"CANDLE ROW",'\2',false},{"PLAIN WALL ROW",'\3',false},{"ADD 16 ROWS",'\4',false},{"INVISIBLE BLOCK",'!',false},{"GOAL",'#',false},{"COIN",'$',false},{"TORCH",'*',false},{"TORCH ALT",'+',false},
 {"PLATFORM A",'A',false},{"PLATFORM B",'B',false},{"PLATFORM C",'C',false},{"PLATFORM D",'D',false},{"PLATFORM E",'E',false},{"PLATFORM F",'F',false},{"PLATFORM G",'G',false},
 {"CANNON BACK",'H',false},{"CANNON FRONT",'I',false},{"CANNON SIDE",'J',false},{"CANNON ROTATING",'K',false},{"POT LARGE",'M',false},{"POT",'N',false},{"BARREL",'O',false},{"COLUMN",'P',false},{"COLUMN SMALL",'Q',false},{"ROCKET LAUNCHER",'R',false},{"SHOP",'S',false},{"TREE",'T',false},{"PLANT",'U',false},{"FENCE",'/',false},
 {"SLIME",'a',false},{"BEE",'b',false},{"SQUID",'c',false},{"WALLABY",'d',false},{"TURTLE",'e',false},{"KIWI",'f',false},{"GHOST",'g',false},{"MUSHROOM",'h',false},{"FISH",'i',false},{"BARREL ENEMY",'j',false},{"HAMMER",'k',false},{"MINE FAN",'m',false},{"SPIKE A",'o',false},{"SPIKE B",'p',false},{"FAN A",'q',false},{"FAN B",'r',false},{"FAN C",'s',false},{"FLOOR FAN",'t',false},{"CEILING SPIKE",'u',false},{"FENCE DOOR A",'v',false},{"FENCE DOOR B",'w',false},{"MINE A",'x',false},{"MINE B",'y',false},{"JUMP SPIKE",'z',false},
 {"KING WALLABY",'0',false},{"KING SLIME",'1',false},{"KING MUSHROOM",'2',false},{"KING BEE",'3',false},{"KING SQUID",'4',false},{"QUEEN SLIME",'5',false},
 {"DRAGON BOSS",'6',false},{"GENIE BOSS",'7',false},{"NEST BOSS",'8',false},{"WIZARD BOSS",'9',false}};
 return options;
}
class MapEditor {
public:
 LevelData map; int x=2,z=1,selected=0; bool palette=false,chooseWorld=true; bool dirty=false;
 MapEditor(){map.world=0;map.level=0;map.walls.assign(48,'-');map.cells.resize(240);for(auto& c:map.cells){c.floor='0';c.object='-';}map.cells[static_cast<std::size_t>(46)*5+2].object='#';}
 explicit MapEditor(LevelData level):map(std::move(level)),chooseWorld(false){}
 void Move(int dx,int dz){x=std::clamp(x+dx,0,4);z=std::clamp(z+dz,0,map.Rows()-1);}
 void Select(int delta){const auto n=static_cast<int>(EditorBrushes().size());selected=(selected+delta+n)%n;}
 void World(int delta){map.world=(map.world+delta+4)%4;}
 void Paint(){auto& cell=map.cells[static_cast<std::size_t>(z)*5+x];const auto& brush=EditorBrushes()[static_cast<std::size_t>(selected)];
  if(brush.code==4){if(map.Rows()<512){const std::size_t add=static_cast<std::size_t>((std::min)(16,512-map.Rows()));
      map.walls.insert(map.walls.end(),add,'-');map.cells.insert(map.cells.end(),add*5,LevelCell{'0','-'});dirty=true;}return;}
  if(brush.floor)cell.floor=brush.code;
  else if(brush.code>=1&&brush.code<=3){map.walls[static_cast<std::size_t>(z)]=brush.code==1?'W':brush.code==2?'C':'-';
      map.hasWater=std::find(map.walls.begin(),map.walls.end(),'W')!=map.walls.end();}
  else {
      if(brush.code=='#'||(brush.code>='6'&&brush.code<='9'))for(auto& existing:map.cells)
          if((brush.code=='#'&&existing.object=='#')||(brush.code>='6'&&brush.code<='9'&&existing.object>='6'&&existing.object<='9'))existing.object='-';
      cell.object=brush.code;
  }
  dirty=true;}
 void Erase(){auto& c=map.cells[static_cast<std::size_t>(z)*5+x];if(c.object!='-'||c.floor!='0'){c.object='-';c.floor='0';dirty=true;}}
 void AdjustHeight(int delta){auto& c=map.cells[static_cast<std::size_t>(z)*5+x];int h=map.Height(x,z);if(h<0)h=0;else h=std::clamp(h+delta,0,9);char value=static_cast<char>('0'+h);if(c.floor!=value){c.floor=value;dirty=true;}}
 void SetWater(bool water){std::fill(map.walls.begin(),map.walls.end(),water?'W':'-');map.hasWater=water;dirty=true;}
};
}
