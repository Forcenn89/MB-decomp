#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <limits>
#include <vector>

namespace magebros::vulkan {
// One shared output clock keeps rapid shots and impacts in sync. Sample data
// is immutable and cached by the playback worker, independently of each voice.
class SoundMixer {
public:
    static constexpr unsigned SampleRate=22050;
    using Clip=std::vector<float>; // interleaved stereo, [-1, 1]
    void Play(unsigned id,std::shared_ptr<const Clip> clip,float volume,float pan,bool looping,
              std::uint64_t eventFrame=(std::numeric_limits<std::uint64_t>::max)()) {
        if(eventFrame==(std::numeric_limits<std::uint64_t>::max)())eventFrame=clock_;
        if(!clip||clip->size()<2||volume<=0||pan<=-3||pan>=3)return;
        // Two projectiles can hit the same enemy in the same simulation tick.
        // Keep one attack transient instead of doubling the identical waveform.
        for(const auto& v:voices_)
            if(v.id==id&&std::abs(v.pan-pan)<.03f&&
               ((looping&&v.looping)||(eventFrame>=v.started&&eventFrame-v.started<SampleRate/100)))return;
        if(voices_.size()>=128){
            auto it=std::find_if(voices_.begin(),voices_.end(),[](const Voice& v){return !v.looping;});
            if(it==voices_.end())return;
            voices_.erase(it);
        }
        float attenuation=1;
        if(pan<-1)attenuation=(pan+3)*.5f;
        else if(pan>1)attenuation=(3-pan)*.5f;
        const float gain=std::clamp(volume,0.f,1.f)*attenuation*.7f;
        const float p=std::clamp(pan*.5f,-1.f,1.f);
        voices_.push_back({id,std::move(clip),0,eventFrame,gain*(p>0?1-p:1),gain*(p<0?1+p:1),pan,looping});
    }
    void Render(std::int16_t* output,std::size_t frames) {
        for(std::size_t i=0;i<frames;++i){
            float left=0,right=0;
            for(auto& v:voices_){
                if(v.cursor+1>=v.clip->size()){
                    if(v.looping)v.cursor=0;
                    else continue;
                }
                left+=(*v.clip)[v.cursor++]*v.left;
                right+=(*v.clip)[v.cursor++]*v.right;
            }
            output[i*2]=Limit(left);output[i*2+1]=Limit(right);
        }
        clock_+=frames;
        voices_.erase(std::remove_if(voices_.begin(),voices_.end(),[](const Voice& v){
            return !v.looping&&v.cursor>=v.clip->size();
        }),voices_.end());
    }
    std::size_t ActiveVoices() const{return voices_.size();}
private:
    static std::int16_t Limit(float sample){
        // Soft knee above normal playback peaks prevents hard clipping during
        // a crowd of simultaneous impacts, without changing quiet samples.
        const float a=std::abs(sample);
        if(a>.9f)sample=std::copysign(.9f+.1f*(a-.9f)/(.1f+a-.9f),sample);
        return static_cast<std::int16_t>(std::lround(std::clamp(sample,-1.f,1.f)*32767.f));
    }
    struct Voice{unsigned id;std::shared_ptr<const Clip> clip;std::size_t cursor;
        std::uint64_t started;float left,right,pan;bool looping;};
    std::vector<Voice> voices_;
    std::uint64_t clock_=0;
};
} // namespace magebros::vulkan
