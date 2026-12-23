#include "../menu/midi_file.hpp"
#include <cassert>
#include <iostream>
using namespace magebros::vulkan::midi_file;
int main(){
 for(int i=1;i<=6;++i){
  const auto p=std::filesystem::path("baseline_stage1/original")/("Music0"+std::to_string(i)+".mid");
  const auto data=ReadFile(p);std::uint16_t ppqn=0;auto tracks=ParseMidi(data,ppqn);std::uint64_t end=0;auto ev=MergeTracks(tracks,end);
  assert(ppqn>0&&end>0&&!ev.empty());std::uint64_t prev=0;int notes=0,tempos=0,sysex=0;
  for(const auto& e:ev){assert(e.tick>=prev);prev=e.tick;notes+=(e.status&0xf0)==0x90&&e.second;tempos+=e.tempo;sysex+=!e.sysex.empty();}
  assert(notes>0&&prev<=end&&sysex>0);std::cout<<p.filename().string()<<": "<<ev.size()<<" events, "<<notes<<" notes, "<<tempos<<" tempo changes, "<<sysex<<" system messages\n";
 }
}
