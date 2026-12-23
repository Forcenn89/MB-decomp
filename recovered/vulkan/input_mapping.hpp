#pragma once

#include "gamepad.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace magebros::vulkan {

enum class GameAction : std::uint8_t {
    Up, Down, Left, Right, Back, Fire, Start, Jump, Count
};

enum class GamepadBindingType : std::uint8_t {
    None, Standard, XInputButton, XInputAxis,
    DirectInputButton, DirectInputPov, DirectInputAxis
};

struct ActionBinding {
    std::uint8_t keyboardScan = 0xff;
    GamepadBindingType gamepadType = GamepadBindingType::None;
    std::uint8_t gamepadCode = 0;
};

struct PlayerMapping {
    std::uint8_t controllerSlot = 0;
    std::array<ActionBinding, static_cast<std::size_t>(GameAction::Count)> actions{};
};

struct KeyMapping {
    std::array<PlayerMapping, 2> players{};
};

inline KeyMapping NormalizeKeyMapping(KeyMapping mapping) {
    for (auto& player : mapping.players) for (auto& binding : player.actions) {
        if (binding.keyboardScan != 0xff) {
            binding.gamepadType = GamepadBindingType::None;
            binding.gamepadCode = 0;
        } else if (binding.gamepadType == GamepadBindingType::None) {
            binding.gamepadCode = 0;
        }
    }
    return mapping;
}

inline constexpr bool IsDirectionAction(GameAction action) {
    return action == GameAction::Up || action == GameAction::Down ||
           action == GameAction::Left || action == GameAction::Right;
}

inline constexpr std::uint8_t GameActionIndex(GameAction action) {
    return static_cast<std::uint8_t>(action);
}

inline KeyMapping DefaultKeyMapping() {
    KeyMapping mapping{};
    constexpr std::uint8_t keyboard[2][8] = {
        {0xc8, 0xd0, 0xcb, 0xcd, 0x01, 0x9d, 0x1c, 0x36},
        {0x11, 0x1f, 0x1e, 0x20, 0x01, 0x1d, 0x1c, 0x2a}
    };
    for (std::size_t player = 0; player < mapping.players.size(); ++player) {
        mapping.players[player].controllerSlot = static_cast<std::uint8_t>(player);
        for (std::size_t action = 0; action < mapping.players[player].actions.size(); ++action) {
            auto& binding = mapping.players[player].actions[action];
            binding.keyboardScan = keyboard[player][action];
            binding.gamepadType = GamepadBindingType::None;
            binding.gamepadCode = 0;
        }
    }
    return mapping;
}

inline bool StandardGamepadActionDown(const GamepadState& pad, GameAction action,
                                      bool includeAnalog = true) {
    if (!pad.connected) return false;
    switch (action) {
    case GameAction::Up:
        return (pad.directions & kGamepadUp) ||
               (includeAnalog && pad.y > 0.55f);
    case GameAction::Down:
        return (pad.directions & kGamepadDown) ||
               (includeAnalog && pad.y < -0.55f);
    case GameAction::Left:
        return (pad.directions & kGamepadLeft) ||
               (includeAnalog && pad.x < -0.55f);
    case GameAction::Right:
        return (pad.directions & kGamepadRight) ||
               (includeAnalog && pad.x > 0.55f);
    case GameAction::Back: return (pad.buttons & kGamepadCancel) != 0;
    case GameAction::Fire: return (pad.buttons & kGamepadFire) != 0;
    case GameAction::Start: return (pad.buttons & kGamepadConfirm) != 0;
    case GameAction::Jump: return (pad.buttons & kGamepadJump) != 0;
    case GameAction::Count: return false;
    }
    return false;
}

inline bool GamepadActionDown(const GamepadState& pad, const ActionBinding& binding,
                              GameAction action, bool includeAnalog = true) {
    if (!pad.connected || binding.keyboardScan != 0xff) return false;
    switch (binding.gamepadType) {
    case GamepadBindingType::None: return false;
    case GamepadBindingType::Standard:
        return StandardGamepadActionDown(pad, action, includeAnalog);
    case GamepadBindingType::XInputButton:
        if (pad.api != 1) return false;
        if (binding.gamepadCode == 16) return pad.leftTrigger >= 30;
        if (binding.gamepadCode == 17) return pad.rightTrigger >= 30;
        return binding.gamepadCode < 16 &&
               (pad.rawButtons & (std::uint32_t{1} << binding.gamepadCode)) != 0;
    case GamepadBindingType::XInputAxis:
        if (pad.api != 1) return false;
        switch (binding.gamepadCode) {
        case 0: return pad.x < -0.55f;
        case 1: return pad.x > 0.55f;
        case 2: return pad.y < -0.55f;
        case 3: return pad.y > 0.55f;
        case 4: return pad.rightX < -0.55f;
        case 5: return pad.rightX > 0.55f;
        case 6: return pad.rightY < -0.55f;
        case 7: return pad.rightY > 0.55f;
        default: return false;
        }
    case GamepadBindingType::DirectInputButton:
        return pad.api == 2 && binding.gamepadCode < 32 &&
               (pad.rawButtons & (std::uint32_t{1} << binding.gamepadCode)) != 0;
    case GamepadBindingType::DirectInputPov:
        if (pad.api != 2) return false;
        switch (binding.gamepadCode) {
        case 0: return (pad.rawPovDirections & kGamepadUp) != 0;
        case 1: return (pad.rawPovDirections & kGamepadRight) != 0;
        case 2: return (pad.rawPovDirections & kGamepadDown) != 0;
        case 3: return (pad.rawPovDirections & kGamepadLeft) != 0;
        default: return false;
        }
    case GamepadBindingType::DirectInputAxis:
        if (pad.api != 2) return false;
        switch (binding.gamepadCode) {
        case 0: return pad.x < -0.55f;
        case 1: return pad.x > 0.55f;
        case 2: return pad.y < -0.55f;
        case 3: return pad.y > 0.55f;
        default: return false;
        }
    }
    return false;
}

} // namespace magebros::vulkan
