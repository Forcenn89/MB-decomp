#pragma once

#include <cstdint>

namespace magebros::vulkan {

// Normalized controller state shared by the Win32 frontend and the recovered
// menu/gameplay input adapters. Axes use the usual screen/gamepad convention:
// positive X is right, positive Y is up.
struct GamepadState {
    bool connected = false;
    float x = 0.0f;
    float y = 0.0f;
    float rightX = 0.0f;
    float rightY = 0.0f;
    std::uint16_t buttons = 0;
    std::uint8_t directions = 0;
    std::uint8_t api = 0; // 1 = XInput, 2 = DirectInput
    std::uint8_t deviceSlot = 0;
    std::uint32_t rawButtons = 0;
    std::uint8_t rawPovDirections = 0;
    std::uint8_t leftTrigger = 0;
    std::uint8_t rightTrigger = 0;
};

inline constexpr std::uint16_t kGamepadFire = 1u << 0;
inline constexpr std::uint16_t kGamepadJump = 1u << 1;
inline constexpr std::uint16_t kGamepadConfirm = 1u << 2;
inline constexpr std::uint16_t kGamepadCancel = 1u << 3;

inline constexpr std::uint8_t kGamepadLeft = 1u << 0;
inline constexpr std::uint8_t kGamepadRight = 1u << 1;
inline constexpr std::uint8_t kGamepadUp = 1u << 2;
inline constexpr std::uint8_t kGamepadDown = 1u << 3;

} // namespace magebros::vulkan
