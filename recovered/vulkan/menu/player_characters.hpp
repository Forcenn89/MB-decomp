#pragma once
#include "player_model_catalog.hpp"

namespace magebros::vulkan {
inline constexpr std::array<const char*,5> kPlayerPoseFiles{
    "stand.x","walk1.x","walk2.x","fall.x","jump.x"};
class PlayerCharacters : public PlayerModelCatalog {
public:
    explicit PlayerCharacters(const std::filesystem::path& root)
        : PlayerModelCatalog(root,kPlayerPoseFiles,{{L"Standard1",{},355},{L"Standard2",{},360}},true) {}
    PlayerModelSource Resolve(std::uint16_t resource) const {
        unsigned player=0,pose=0;
        if(resource>=355&&resource<=359){player=0;pose=resource-355;}
        else if(resource>=360&&resource<=364){player=1;pose=resource-360;}
        else return {resource,{}};
        const auto& entry=Entry(player);
        if(entry.standardBase)return {static_cast<std::uint16_t>(entry.standardBase+pose),{}};
        return {resource,entry.directory/kPlayerPoseFiles[pose]};
    }

};
} // namespace magebros::vulkan
