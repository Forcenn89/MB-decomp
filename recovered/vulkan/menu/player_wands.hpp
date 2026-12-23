#pragma once
#include "player_model_catalog.hpp"
#include "../player_wand_resources.hpp"

namespace magebros::vulkan {
inline constexpr std::array<const char*,12> kPlayerWandFiles{{
    "hand1.x","hand1blast.x","hand2.x","hand2blast.x","hand3.x","hand3blast.x",
    "hand1x.x","hand1blastx.x","hand2x.x","hand2xblast.x","hand3x.x","hand3xblast.x"}};
class PlayerWands : public PlayerModelCatalog {
public:
    explicit PlayerWands(const std::filesystem::path& root)
        :PlayerModelCatalog(root,kPlayerWandFiles,{{L"Standard",{},0}},false) {}
    PlayerModelSource Resolve(std::uint16_t resource) const {
        const int player=PlayerWandOwner(resource);
        if(player<0)return {resource,{}};
        const auto pose=PlayerWandPose(resource);
        const auto& entry=Entry(static_cast<unsigned>(player));
        if(entry.directory.empty())return {kOriginalPlayerWands[pose],{}};
        return {resource,entry.directory/kPlayerWandFiles[pose]};
    }
};
} // namespace magebros::vulkan

