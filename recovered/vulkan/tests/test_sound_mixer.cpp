#include "../menu/sound_mixer.hpp"
#include <array>
#include <cassert>
#include <iostream>
using magebros::vulkan::SoundMixer;
int main(){
 auto clip=std::make_shared<SoundMixer::Clip>(4410,.25f);
 SoundMixer mix;std::array<std::int16_t,440> block{};
 mix.Play(1,clip,1,0,false);mix.Play(1,clip,1,0,false);
 assert(mix.ActiveVoices()==1); // Same-tick double projectile impact is one transient.
 mix.Render(block.data(),220);const auto one=block[0];assert(one>0);
 mix.Play(1,clip,1,0,false);assert(mix.ActiveVoices()==2);
 mix.Render(block.data(),220);assert(block[0]==one*2||block[0]==one*2+1);
 // New sounds overlap; they do not rewind or truncate an older voice.
 for(int i=0;i<10;++i)mix.Render(block.data(),220);
 assert(mix.ActiveVoices()==0);
 // Buffer lookahead must not turn two requests from one game tick into two transients.
 SoundMixer timed;timed.Play(1,clip,1,0,false,1000);timed.Render(block.data(),220);
 timed.Render(block.data(),220);timed.Render(block.data(),220);
 timed.Play(1,clip,1,0,false,1001);assert(timed.ActiveVoices()==1);
 timed.Play(1,clip,1,0,false,1400);assert(timed.ActiveVoices()==2);
 SoundMixer stereo;stereo.Play(1,clip,1,2,false);stereo.Render(block.data(),220);
 assert(block[0]==0&&block[1]>0);
 stereo.Play(2,clip,1,-2,false);stereo.Render(block.data(),220);
 assert(block[0]>0&&block[1]>0);
 SoundMixer crowd;auto loud=std::make_shared<SoundMixer::Clip>(4410,1.f);
 for(unsigned i=0;i<160;++i)crowd.Play(i,loud,1,0,false);
 assert(crowd.ActiveVoices()==128);crowd.Render(block.data(),220);
 for(auto s:block)assert(s>0); // No overflow or sign reversal on dense overlap.
 SoundMixer rapid;
 for(int frame=0;frame<1200;++frame){
  if(frame%10==0)rapid.Play(1,clip,1,0,false);
  if(frame%10==1){rapid.Play(2,clip,1,.1f,false);rapid.Play(2,clip,1,.1f,false);}
  rapid.Render(block.data(),220);assert(rapid.ActiveVoices()<=4);
 }
 for(int i=0;i<12;++i)rapid.Render(block.data(),220);
 assert(rapid.ActiveVoices()==0);
 SoundMixer loops;loops.Play(1,clip,1,0,true);loops.Play(1,clip,1,0,true);
 for(int i=0;i<20;++i)loops.Render(block.data(),220);
 assert(loops.ActiveVoices()==1&&block[0]>0);
 std::cout<<"PASS: rapid overlapping shots, double hits, stereo, headroom, voice recycling and loops\n";
}
