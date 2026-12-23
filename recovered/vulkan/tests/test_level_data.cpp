#include "level_data.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <set>
using namespace magebros::vulkan;
int main(){
 LevelData unchanged;unchanged.world=3;std::string invalidError;
 if(ParseLevel("bad data",0,0,unchanged,invalidError)||invalidError.empty()||unchanged.world!=3)return 10;
 if(LevelResourceId(-1,0)||LevelResourceId(0,10)||LevelResourceId(4,0))return 11;
 std::size_t totalRows=0,rects=0,objects=0,maxVerts=0;std::set<int> unique;
 for(int w=0;w<4;w++)for(int l=0;l<10;l++){
  auto id=LevelResourceId(w,l);if(!unique.insert(id).second)return 1;
  const auto path=std::string("baseline_stage1/assets/maps_candidate/RT_RCDATA_")+std::to_string(id)+"_0409.txt";
  std::ifstream f(path,std::ios::binary);std::string input{std::istreambuf_iterator<char>(f),{}};
  LevelData map;LevelGeometry geo;std::string error;
  if(!ParseLevel(input,w,l,map,error)||!BuildLevelGeometry(map,geo,error)){std::cerr<<w<<'-'<<l<<" "<<error<<'\n';return 2;}
  for(auto* mesh:{&geo.main,&geo.underground,&geo.goal}){
   if(mesh->indices.size()%3||mesh->vertices.size()%4)return 3;
   for(auto i:mesh->indices)if(i>=mesh->vertices.size())return 4;
   rects+=mesh->indices.size()/6;maxVerts=(std::max)(maxVerts,mesh->vertices.size());
  }
  totalRows+=map.walls.size();objects+=geo.objects.size();
 }
 if(unique.size()!=40||totalRows!=5391)return 12;
 std::cout<<"PASS: maps="<<unique.size()<<" rows="<<totalRows<<" rects="<<rects<<" objects="<<objects<<" largest_batch_vertices="<<maxVerts<<'\n';
}
