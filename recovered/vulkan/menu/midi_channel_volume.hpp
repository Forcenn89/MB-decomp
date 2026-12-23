#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace magebros::vulkan {
// MIDI CC7 belongs to the synthesizer channels, not the Windows audio session.
class MidiChannelVolume {
    struct Event { std::uint64_t tick; unsigned channel, value; };
    std::vector<Event> events_;
    std::array<unsigned,16> base_{};
    std::size_t next_=0;
    std::uint64_t tick_=0;
    int percent_=100;
public:
    MidiChannelVolume(){Reset();}
    void Clear(){events_.clear();Reset();}
    void Add(std::uint64_t tick,unsigned channel,unsigned value){events_.push_back({tick,channel,value});}
    void Reset(){base_.fill(100);next_=0;tick_=0;}
    bool Advance(std::uint64_t tick){
        bool changed=false;
        if(tick<tick_){Reset();changed=true;}
        tick_=tick;
        while(next_<events_.size()&&events_[next_].tick<=tick){
            const auto& e=events_[next_++];base_[e.channel]=e.value;changed=true;
        }
        return changed;
    }
    void SetPercent(int value){percent_=(std::clamp)(value,0,100);}
    unsigned Scaled(unsigned channel) const{return (base_[channel]*static_cast<unsigned>(percent_)+50)/100;}
    unsigned ScaleEvent(unsigned value) const{return (value*static_cast<unsigned>(percent_)+50)/100;}
};
}
