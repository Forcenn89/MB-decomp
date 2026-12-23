#include "legacy_compat.hpp"
#include <algorithm>
#include <new>

namespace magebros::vulkan::legacy {
#include "../../src/XPlatform.cpp"

XShadowOnPlatform::XShadowOnPlatform(XGameObject* owner)
    : game(owner), pPlatformBox(nullptr) {
    if (game && game->app)
        for (auto& id : drawIds_) id = game->app->GetModelList()->AllocateDrawId();
}
XShadowOnPlatform::~XShadowOnPlatform() = default;
void XShadowOnPlatform::SetPlatformBoxPtr(XCollideBox* box) {
    pPlatformBox = box;
}
void XShadowOnPlatform::Render() {
    if (!game || !game->app || !pPlatformBox) {
        return;
    }
    RenderShadow(game->heroA, drawIds_[0]);
    RenderShadow(game->heroB, drawIds_[1]);
}

void XShadowOnPlatform::RenderShadow(XHeroBase* hero, std::uint32_t drawId) {
    if (!hero) {
        return;
    }
    const auto state = hero->GetLiveState();
    if (state != XHeroBase::NORMAL && state != XHeroBase::DYING) {
        return;
    }

    constexpr float heroHalf = 17.5f;
    constexpr float shadowSize = heroHalf * 2.0f;
    constexpr float platformHalf = 20.0f;
    constexpr float floorOffset = 0.35f;
    constexpr float fadeHeight = 200.0f;
    const auto& heroPos = hero->GetPos();
    const auto& boxPos = pPlatformBox->Pos();
    const float platformTop = pPlatformBox->Node2().y;
    if (heroPos.y < platformTop) {
        return;
    }

    const float left = (std::max)(heroPos.x - heroHalf, boxPos.x - platformHalf);
    const float right = (std::min)(heroPos.x + heroHalf, boxPos.x + platformHalf);
    const float nearZ = (std::max)(heroPos.z - heroHalf, boxPos.z - platformHalf);
    const float farZ = (std::min)(heroPos.z + heroHalf, boxPos.z + platformHalf);
    if (right <= left || farZ <= nearZ) {
        return;
    }

    const float altitude = heroPos.y - platformTop;
    const float sizeFactor = std::clamp(1.0f - altitude / fadeHeight, 0.45f, 1.0f);
    DrawPart shadow{};
    shadow.resource = ParticleDrawResource(0x0a3);
    shadow.drawId = drawId;
    shadow.position = {(left + right) * 0.5f, platformTop + floorOffset,
                       (nearZ + farZ) * 0.5f};
    shadow.scale = shadowSize * sizeFactor;
    shadow.scaleX = (right - left) / shadowSize;
    shadow.scaleZ = (farZ - nearZ) / shadowSize;
    shadow.alpha = std::clamp(0.62f - altitude * 0.0035f, 0.16f, 0.62f);
    game->app->models.draws.push_back(shadow);
}
} // namespace magebros::vulkan::legacy
