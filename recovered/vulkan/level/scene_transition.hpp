#pragma once

#include "scene_data.hpp"

#include <algorithm>

namespace magebros::vulkan {

inline constexpr int kWipeTicks=254;
inline constexpr std::uint16_t kWipeBitmap=0x218; // 64x64 black tile.

inline void AppendSceneWipe(std::vector<SceneDraw>& draws,int ticks,bool opening,
                            HudAnchor anchor=HudAnchor::FullScreen) {
    // Original XProcessObject fades use thirty 16-pixel strips.
    for(int row=0;row<30;++row){
        const int pixels=std::clamp(ticks-20-row*5,0,64)/4;
        const int height=opening?16-pixels:pixels;
        if(!height)continue;
        SceneDraw strip{};
        strip.resource=HudResource(kWipeBitmap);
        strip.position[1]=static_cast<float>(row*16+(opening?pixels:0));
        strip.scaleX=640.0f/64.0f;
        strip.scaleY=static_cast<float>(height)/64.0f;
        strip.screenSpace=true;
        strip.anchor=anchor;
        draws.push_back(strip);
    }
}

enum class LevelOutcome { Playing, Cleared, Lost };
enum class LevelDestination { Map, NextLevel, Ending };

inline LevelDestination DestinationAfterLevel(LevelOutcome outcome,int world,int level){
    if(outcome!=LevelOutcome::Cleared)return LevelDestination::Map;
    if(level<9)return LevelDestination::NextLevel;
    return world==3?LevelDestination::Ending:LevelDestination::Map;
}

class LevelTransition {
public:
    LevelOutcome Outcome() const { return outcome_; }
    bool Simulating() const {
        return openingTicks_==kWipeTicks && (outcome_==LevelOutcome::Playing || finishTicks_<HoldTicks());
    }
    bool Ready() const {
        return outcome_!=LevelOutcome::Playing && finishTicks_==HoldTicks()+kWipeTicks;
    }
    void Advance(bool cleared,bool lost){
        if(openingTicks_<kWipeTicks){
            ++openingTicks_;
        }else if(outcome_==LevelOutcome::Playing){
            if(cleared)outcome_=LevelOutcome::Cleared;
            else if(lost)outcome_=LevelOutcome::Lost;
        }else if(!Ready()){
            ++finishTicks_;
        }
    }
    void AppendDraws(std::vector<SceneDraw>& draws) const {
        if(openingTicks_<kWipeTicks)AppendSceneWipe(draws,openingTicks_,true);
        else if(outcome_!=LevelOutcome::Playing && finishTicks_>=HoldTicks())
            AppendSceneWipe(draws,finishTicks_-HoldTicks(),false);
    }
private:
    int HoldTicks() const { return outcome_==LevelOutcome::Cleared?201:301; }
    int openingTicks_=0,finishTicks_=0;
    LevelOutcome outcome_=LevelOutcome::Playing;
};

} // namespace magebros::vulkan
