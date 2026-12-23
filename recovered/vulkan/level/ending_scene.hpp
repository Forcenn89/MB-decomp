#pragma once

#include "scene_transition.hpp"

#include <utility>

namespace magebros::vulkan {

bool BuildEndingScene(const SceneBitmapLoader&,const SceneModelLoader&,SceneData&,std::string& error);
std::array<float,16> EndingCameraMatrix();

class EndingSequence {
public:
    explicit EndingSequence(SceneBitmapSizes bitmaps):bitmaps_(std::move(bitmaps)) {}
    // Returns true once, when the last credit card is dismissed.
    bool Advance(int ticks,bool dismiss);
    bool Finished() const { return closingTicks_>=kWipeTicks; }
    // The original increments the UV offset by 0.008 each render step.
    // Use its 60 Hz rate independently of the monitor's refresh rate.
    double ScrollTicks() const { return ticks_*0.6; }
    void BuildDraws(std::vector<SceneDraw>& draws,int fps=-1) const;
private:
    static constexpr int kCardWait=200,kCardSlide=200,kCardHold=500;
    static constexpr int kCardTime=kCardWait+kCardSlide+kCardHold+kCardSlide;
    static constexpr int kFirstCard=kWipeTicks+300;
    static constexpr int kWaitForInput=kFirstCard+3*kCardTime+kCardWait+kCardSlide;
    SceneBitmapSizes bitmaps_;
    std::uint64_t ticks_=0;
    int creditTicks_=0,closingTicks_=-1;
};

} // namespace magebros::vulkan
