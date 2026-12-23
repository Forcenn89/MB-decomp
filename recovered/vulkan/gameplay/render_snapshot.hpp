#pragma once

#include "legacy_compat.hpp"
#include "../level/scene_data.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace magebros::vulkan {

inline SceneDraw ToSceneDraw(const legacy::DrawPart& part) {
    return {part.resource, {part.position.x, part.position.y, part.position.z},
            part.yaw, part.pitch, part.roll, part.scale, part.alpha, part.white,
            part.screenSpace, part.scaleX, part.scaleY, part.scaleZ, part.anchor};
}

// The simulation stays at 100 Hz. Interpolate just the render poses between
// its last two ticks, including when the swapchain presents at 60 or 144 Hz.
class GameplaySnapshots {
public:
    GameplaySnapshots() = default;
    GameplaySnapshots(const GameplaySnapshots&) = delete;
    GameplaySnapshots& operator=(const GameplaySnapshots&) = delete;

    void Reset(legacy::Runtime& runtime) {
        current_.Capture(runtime);
        previous_.cameraY = current_.cameraY;
        previous_.cameraZ = current_.cameraZ;
        previous_.waterTicks = current_.waterTicks;
        previousById_.clear();
    }

    void BeforeLastTick(legacy::Runtime& runtime, bool onlyTick) {
        previousById_.clear();
        if (onlyTick) std::swap(previous_, current_);
        else previous_.Capture(runtime);
        for (const auto& part : previous_.parts)
            if (part.drawId) previousById_.push_back(&part);
        std::sort(previousById_.begin(), previousById_.end(), [](const auto* a, const auto* b) {
            return a->drawId < b->drawId;
        });
    }

    void AfterTicks(legacy::Runtime& runtime) { current_.Capture(runtime); }
    float CameraY(float blend) const { return Mix(previous_.cameraY, current_.cameraY, blend); }
    float CameraZ(float blend) const { return Mix(previous_.cameraZ, current_.cameraZ, blend); }
    double WaterTicks(float blend) const {
        return previous_.waterTicks + (current_.waterTicks - previous_.waterTicks) * blend;
    }

    void BuildDraws(std::vector<SceneDraw>& draws, const std::vector<legacy::DrawPart>& hud, float blend) const {
        draws.clear();
        draws.reserve(current_.parts.size() + hud.size());
        for (const auto& part : current_.parts) {
            auto draw = ToSceneDraw(part);
            const auto before = std::lower_bound(previousById_.begin(), previousById_.end(), part.drawId,
                [](const legacy::DrawPart* old, std::uint32_t id) { return old->drawId < id; });
            if (before != previousById_.end() && (*before)->drawId == part.drawId)
                BlendPart(draw, **before, part, blend);
            draws.push_back(draw);
        }
        for (const auto& part : hud) draws.push_back(ToSceneDraw(part));
    }

private:
    struct Pose {
        std::vector<legacy::DrawPart> parts;
        float cameraY = 120.0f;
        float cameraZ = 160.0f;
        double waterTicks = 0.0;

        void Capture(legacy::Runtime& runtime) {
            parts = runtime.Draws();
            cameraY = runtime.CameraY();
            cameraZ = runtime.CameraZ();
            waterTicks = static_cast<double>(runtime.WaterTicks());
        }
    };

    static float Mix(float before, float after, float blend) {
        return before + (after - before) * blend;
    }
    static float MixAngle(float before, float after, float blend) {
        constexpr float fullTurn = 6.28318530717958647692f;
        const float difference = after - before;
        return before + (std::fabs(difference) <= fullTurn * 0.5f
            ? difference : std::remainder(difference, fullTurn)) * blend;
    }
    static void BlendPart(SceneDraw& draw, const legacy::DrawPart& old,
                          const legacy::DrawPart& now, float blend) {
        const auto offset = now.position - old.position;
        const bool shadow = draw.resource == legacy::ParticleDrawResource(0x0a3);
        // Preserve teleports and keep projected shadows on their new floor
        // when they cross a step. The floor height changes in 25-unit steps.
        if (offset.x * offset.x + offset.y * offset.y + offset.z * offset.z > 80.0f * 80.0f ||
            (shadow && std::fabs(offset.y) > 8.0f)) return;

        draw.position = {Mix(old.position.x, now.position.x, blend),
                         Mix(old.position.y, now.position.y, blend),
                         Mix(old.position.z, now.position.z, blend)};
        draw.yaw = MixAngle(old.yaw, now.yaw, blend);
        draw.pitch = MixAngle(old.pitch, now.pitch, blend);
        draw.roll = MixAngle(old.roll, now.roll, blend);
        draw.scale = Mix(old.scale, now.scale, blend);
        draw.scaleX = Mix(old.scaleX, now.scaleX, blend);
        draw.scaleY = Mix(old.scaleY, now.scaleY, blend);
        draw.scaleZ = Mix(old.scaleZ, now.scaleZ, blend);
        draw.alpha = Mix(old.alpha, now.alpha, blend);
    }

    Pose previous_, current_;
    std::vector<const legacy::DrawPart*> previousById_;
};

} // namespace magebros::vulkan
