#pragma once

#include "pause_art.hpp"
#include "player_character_resources.hpp"
#include "../level/scene_transition.hpp"

#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace magebros::vulkan {

constexpr std::uint16_t PauseResource(PauseSprite sprite) {
    const auto index=static_cast<unsigned>(sprite);
    const auto volumeStart=static_cast<unsigned>(PauseSprite::VolumeDigit0);
    // The original pause sprites occupy 800..830; 840..843 are menu labels.
    // Give the additional volume glyphs their own range.
    const auto id=index<volumeStart ? kPauseAtlasId+1+index : 844u+index-volumeStart;
    return HudResource(static_cast<std::uint16_t>(id));
}

constexpr bool PauseResourcesAreDistinct() {
    for(unsigned i=0;i<static_cast<unsigned>(PauseSprite::Count);++i) {
        const auto id=PauseResource(static_cast<PauseSprite>(i));
        for(unsigned j=0;j<i;++j)
            if(id==PauseResource(static_cast<PauseSprite>(j)))return false;
        for(auto label:kPauseMenuLabelIds)if(id==HudResource(label))return false;
        for(auto label:kPlayerCharacterLabelIds)if(id==HudResource(label))return false;
        for(auto label:kPlayerWandLabelIds)if(id==HudResource(label))return false;
    }
    return true;
}
static_assert(PauseResourcesAreDistinct(),"Pause sprite resources overlap menu labels.");

inline SceneBitmap DecodePauseAtlas(std::string_view rgba) {
    const auto count=static_cast<std::size_t>(kPauseAtlasWidth)*kPauseAtlasHeight;
    if(rgba.size()!=count*4)throw std::runtime_error("Invalid pause menu texture.");
    SceneBitmap bitmap{kPauseAtlasWidth,kPauseAtlasHeight,{},kPausePixelScale};
    bitmap.pixels.reserve(count);
    const auto* bytes=reinterpret_cast<const unsigned char*>(rgba.data());
    for(std::size_t i=0;i<rgba.size();i+=4){
        bitmap.pixels.push_back((std::uint32_t(bytes[i+3])<<24)|(std::uint32_t(bytes[i])<<16)|
                                (std::uint32_t(bytes[i+1])<<8)|bytes[i+2]);
    }
    return bitmap;
}

struct PausePlayer {
    int upgrades=0,wand=0;
    bool active=false;
};

enum class PauseCommand { None, Move, VolumeChanged, PreviousCharacter, NextCharacter,
                          PreviousWand, NextWand, Resume, Leave, ToggleFxaa, ToggleAo, ToggleLights, ToggleShadows, ToggleHdTextures };

class PauseMenu {
public:
    bool Paused() const { return state_==State::Paused; }
    bool Leaving() const { return state_==State::Leaving; }
    bool fxaa=false,smaa=false, ambientOcclusion=false,dynamicLights=false,dynamicShadows=false,hdTextures=true;
    bool InPlayerOptions() const { return playerOptions_; }
    int CharacterPlayer() const {
        return playerOptions_&&(optionsSelection_==1||optionsSelection_==3)?
            static_cast<int>((optionsSelection_-1)/2):-1;
    }
    int WandPlayer() const {
        return playerOptions_&&(optionsSelection_==2||optionsSelection_==4)?
            static_cast<int>((optionsSelection_-2)/2):-1;
    }
    bool Open() {
        if(state_!=State::Playing)return false;
        state_=State::Paused;
        selection_=1;
        playerOptions_=false;
        graphicsOptions_=false;
        return true;
    }

    PauseCommand Update(bool cancel,bool navigateUp,bool navigateDown,bool decreaseVolume,
                        bool increaseVolume,bool confirm,int& musicVolume) {
        if(!Paused())return PauseCommand::None;
        if(cancel){
            if(graphicsOptions_){graphicsOptions_=false;selection_=2;return PauseCommand::Move;}
            if(playerOptions_){
                playerOptions_=false;
                selection_=3;
                return PauseCommand::Move;
            }
            state_=State::Playing;
            return PauseCommand::Resume;
        }
        if(graphicsOptions_){
            if(navigateUp!=navigateDown){graphicsSelection_=(graphicsSelection_+(navigateUp?6:1))%7;return PauseCommand::Move;}
            if(graphicsSelection_==0&&(confirm||increaseVolume)){graphicsOptions_=false;selection_=2;return PauseCommand::Move;}
            if(graphicsSelection_==1&&decreaseVolume!=increaseVolume){
                const int next=std::clamp(musicVolume+(increaseVolume?10:-10),0,100);
                if(next!=musicVolume){musicVolume=next;return PauseCommand::VolumeChanged;}
            }
            if(confirm||decreaseVolume!=increaseVolume){
                if(graphicsSelection_==2)return PauseCommand::ToggleFxaa;
                if(graphicsSelection_==3)return PauseCommand::ToggleAo;
                if(graphicsSelection_==4)return PauseCommand::ToggleLights;
                if(graphicsSelection_==5)return PauseCommand::ToggleShadows;
                if(graphicsSelection_==6)return PauseCommand::ToggleHdTextures;
            }
            return PauseCommand::None;
        }
        if(navigateUp!=navigateDown){
            if(playerOptions_)optionsSelection_=(optionsSelection_+(navigateUp?4:1))%5;
            else selection_=(selection_+(navigateUp?3:1))%4;
            return PauseCommand::Move;
        }
        if(playerOptions_){
            if(optionsSelection_==0){
                if(confirm||increaseVolume){
                    playerOptions_=false;
                    selection_=3;
                    return PauseCommand::Move;
                }
                return PauseCommand::None;
            }
            if(decreaseVolume!=increaseVolume){
                if(optionsSelection_%2==1)
                    return increaseVolume?PauseCommand::NextCharacter:PauseCommand::PreviousCharacter;
                return increaseVolume?PauseCommand::NextWand:PauseCommand::PreviousWand;
            }
            return PauseCommand::None;
        }
        if(!confirm)return PauseCommand::None;
        if(selection_==2){graphicsOptions_=true;graphicsSelection_=0;return PauseCommand::Move;}
        if(selection_==3){
            playerOptions_=true;
            optionsSelection_=0;
            return PauseCommand::Move;
        }
        if(selection_>=2)return PauseCommand::None;
        state_=selection_==0?State::Leaving:State::Playing;
        return selection_==0?PauseCommand::Leave:PauseCommand::Resume;
    }

    // Preserve the original compact update signature for legacy callers.
    PauseCommand Update(bool cancel,bool navigate,bool confirm) {
        if(!Paused())return PauseCommand::None;
        if(cancel){
            if(graphicsOptions_){graphicsOptions_=false;selection_=2;return PauseCommand::Move;}
            if(playerOptions_){
                playerOptions_=false;
                selection_=3;
                return PauseCommand::Move;
            }
            state_=State::Playing;
            return PauseCommand::Resume;
        }
        if(navigate){
            if(playerOptions_)optionsSelection_=(optionsSelection_+1)%5;
            else selection_=selection_==1?0:1;
            return PauseCommand::Move;
        }
        if(!confirm)return PauseCommand::None;
        if(!playerOptions_&&selection_==3){
            playerOptions_=true;
            optionsSelection_=0;
            return PauseCommand::Move;
        }
        if(playerOptions_&&optionsSelection_==0){
            playerOptions_=false;
            selection_=3;
            return PauseCommand::Move;
        }
        if(playerOptions_)return PauseCommand::None;
        state_=selection_==0?State::Leaving:State::Playing;
        return selection_==0?PauseCommand::Leave:PauseCommand::Resume;
    }

    void AppendDraws(std::vector<SceneDraw>& draws,const std::array<PausePlayer,2>& players,
                     int musicVolume=100,std::array<float,2> characterWidths={},
                     std::array<float,2> wandWidths={},std::array<float,17> pauseLabelWidths={}) const {
        if(!Paused())return;
        SceneDraw shade{};
        shade.resource=HudResource(kWipeBitmap);
        shade.screenSpace=true;
        shade.anchor=HudAnchor::FullScreen;
        shade.scaleX=640.0f/64.0f;
        shade.scaleY=480.0f/64.0f;
        shade.alpha=0.5f;
        draws.push_back(shade);

        const auto width=[](PauseSprite id){return static_cast<float>(
            kPauseSprites[static_cast<unsigned>(id)].width/kPausePixelScale);};
        const auto height=[](PauseSprite id){return static_cast<float>(
            kPauseSprites[static_cast<unsigned>(id)].height/kPausePixelScale);};
        const auto sprite=[&](PauseSprite id,float x,float y,float scaleX=1.0f,float scaleY=1.0f){
            SceneDraw draw{};
            draw.resource=PauseResource(id);
            draw.position={x,y,0};
            draw.scaleX=scaleX;
            draw.scaleY=scaleY;
            draw.screenSpace=true;
            draws.push_back(draw);
        };
        const auto center=[&](PauseSprite id,float x,float y){sprite(id,x-width(id)*0.5f,y);};
        const auto pauseLabel=[&](unsigned index,float labelWidth,float y,float centerX=320.0f){
            if(labelWidth<=0)return;
            SceneDraw draw{};
            draw.resource=HudResource(kPauseMenuLabelIds[index]);
            draw.position={centerX-labelWidth*0.5f,y,0};
            draw.screenSpace=true;
            draws.push_back(draw);
        };
        center(PauseSprite::Heading,320,18);
        if(graphicsOptions_){
            pauseLabel(11,pauseLabelWidths[5],70);
            const unsigned indices[]={graphicsSelection_==0?9u:8u,graphicsSelection_==1?5u:4u,
                (smaa?20u:fxaa?14u:12u)+(graphicsSelection_==2?1u:0u),
                (ambientOcclusion?18u:16u)+(graphicsSelection_==3?1u:0u),
                (dynamicLights?24u:22u)+(graphicsSelection_==4?1u:0u),
                (dynamicShadows?28u:26u)+(graphicsSelection_==5?1u:0u),
                (hdTextures?32u:30u)+(graphicsSelection_==6?1u:0u)};
            const float widths[]={pauseLabelWidths[4],pauseLabelWidths[2],pauseLabelWidths[smaa?10:fxaa?7:6],pauseLabelWidths[ambientOcclusion?9:8],pauseLabelWidths[dynamicLights?12:11],pauseLabelWidths[dynamicShadows?14:13],pauseLabelWidths[hdTextures?16:15]};
            const unsigned volume=static_cast<unsigned>(std::clamp(musicVolume,0,100));
            const unsigned digits[]={volume/100,(volume/10)%10,volume%10};
            const unsigned first=volume>=100?0:volume>=10?1:2;
            constexpr float valueGap=8.0f,digitGap=2.0f;
            float valueWidth=width(PauseSprite::VolumePercent);
            for(unsigned i=first;i<3;++i)
                valueWidth+=width(static_cast<PauseSprite>(static_cast<unsigned>(PauseSprite::VolumeDigit0)+digits[i]))+digitGap;
            for(unsigned row=0;row<7;++row){
                const float y=110+46.0f*row;
                const float rowWidth=row==1?widths[row]+valueGap+valueWidth:widths[row];
                const float labelCenter=row==1?320.0f-rowWidth*0.5f+widths[row]*0.5f:320.0f;
                pauseLabel(indices[row],widths[row],y,labelCenter);
                if(graphicsSelection_==row){
                    center(PauseSprite::ArrowRight,320-rowWidth*.5f-18,y+6);
                    center(PauseSprite::ArrowLeft,320+rowWidth*.5f+18,y+6);
                }
                if(row==1){
                    float x=320-rowWidth*.5f+widths[row]+valueGap;
                    const float valueHeight=std::max(height(PauseSprite::VolumePercent),
                        height(static_cast<PauseSprite>(static_cast<unsigned>(PauseSprite::VolumeDigit0)+digits[first])));
                    const float valueY=y+(32.0f-valueHeight)*0.5f;
                    for(unsigned i=first;i<3;++i){
                        const auto id=static_cast<PauseSprite>(static_cast<unsigned>(PauseSprite::VolumeDigit0)+digits[i]);
                        sprite(id,x,valueY);x+=width(id)+digitGap;
                    }
                    sprite(PauseSprite::VolumePercent,x,valueY+(valueHeight-height(PauseSprite::VolumePercent))*0.5f);
                }
            }
        }else if(playerOptions_){
            pauseLabel(7,pauseLabelWidths[3],70.0f);
            pauseLabel(optionsSelection_==0?9:8,pauseLabelWidths[4],119.0f);
            if(optionsSelection_==0&&pauseLabelWidths[4]>0){
                const float edge=pauseLabelWidths[4]*0.5f+18;
                center(PauseSprite::ArrowRight,320-edge,125);
                center(PauseSprite::ArrowLeft,320+edge,125);
            }
            for(unsigned row=1;row<=4;++row){
                const bool selected=optionsSelection_==row;
                const bool character=row%2==1;
                const unsigned player=(row-1)/2;
                const auto id=character?kPlayerCharacterLabelIds[player*2+(selected?1:0)]:
                                       kPlayerWandLabelIds[player*2+(selected?1:0)];
                const float labelWidth=character?characterWidths[player]:wandWidths[player];
                if(labelWidth<=0)continue;
                SceneDraw label{};
                label.resource=HudResource(id);
                const float y=165.0f+45.0f*(row-1);
                label.position={320.0f-labelWidth*0.5f,y,0};
                label.screenSpace=true;
                draws.push_back(label);
                if(selected){
                    const float edge=labelWidth*0.5f+18.0f;
                    center(PauseSprite::ArrowRight,320-edge,y+6);
                    center(PauseSprite::ArrowLeft,320+edge,y+6);
                }
            }
        }else{
            pauseLabel(selection_==0?1:0,pauseLabelWidths[0],64.0f);
            pauseLabel(selection_==1?3:2,pauseLabelWidths[1],101.0f);
            if(selection_<2){
                const float edge=pauseLabelWidths[selection_==0?0:1]*0.5f+18;
                const float markerY=selection_==0?71.0f:108.0f;
                center(PauseSprite::ArrowRight,320-edge,markerY);
                center(PauseSprite::ArrowLeft,320+edge,markerY);
            }
            pauseLabel(selection_==2?11:10,pauseLabelWidths[5],138);
            if(selection_==2){
                center(PauseSprite::ArrowRight,320-pauseLabelWidths[5]*.5f-18,145);
                center(PauseSprite::ArrowLeft,320+pauseLabelWidths[5]*.5f+18,145);
            }
            if(pauseLabelWidths[3]>0){
                pauseLabel(selection_==3?7:6,pauseLabelWidths[3],178.0f);
                if(selection_==3){
                    const float edge=pauseLabelWidths[3]*0.5f+18.0f;
                    center(PauseSprite::ArrowRight,320-edge,184);
                    center(PauseSprite::ArrowLeft,320+edge,184);
                }
            }
            sprite(PauseSprite::TableRule,119,377,201,0.5f);
            sprite(PauseSprite::TableRule,319,346,0.5f,56);
            constexpr PauseSprite wands[]={PauseSprite::Single,PauseSprite::Double,PauseSprite::Triple,
                                           PauseSprite::SingleX,PauseSprite::DoubleX,PauseSprite::TripleX};
            for(int i=0;i<2;++i){
                const float x=i==0?219.0f:421.0f;
                center(i==0?PauseSprite::Player1:PauseSprite::Player2,x,341);
                const auto& status=players[static_cast<std::size_t>(i)];
                if(!status.active){
                    center(PauseSprite::Inactive,x,394);
                    continue;
                }
                const auto digit=static_cast<PauseSprite>(static_cast<unsigned>(PauseSprite::Digit0)+
                                                          std::clamp(status.upgrades,0,7));
                const float mpWidth=width(PauseSprite::MpUpgrades)+6;
                const float left=x-(mpWidth+width(digit))*0.5f;
                sprite(PauseSprite::MpUpgrades,left,386);
                sprite(digit,left+mpWidth,386);
                center(wands[std::clamp(status.wand,0,5)],x,422);
            }
        }
    }

private:
    enum class State { Playing, Paused, Leaving };
    State state_=State::Playing;
    unsigned selection_=1;
    unsigned optionsSelection_=0;
    bool playerOptions_=false,graphicsOptions_=false;
    unsigned graphicsSelection_=0;
};

} // namespace magebros::vulkan
