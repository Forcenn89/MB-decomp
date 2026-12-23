#pragma once

#include "../input_mapping.hpp"

#include <windows.h>
#include <functional>

namespace magebros::vulkan {

// Returns true only when Save was accepted. `persist` is called before the
// dialog closes; Abort and window-close discard the edited copy.
bool ShowKeyMappingDialog(HINSTANCE instance, HWND owner, KeyMapping& mapping,
                          const std::function<bool(const KeyMapping&)>& persist);

} // namespace magebros::vulkan
