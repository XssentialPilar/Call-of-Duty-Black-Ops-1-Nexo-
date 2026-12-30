#pragma once
#include <atomic>
namespace NexoKeyboard {
    // The window pump and menu can run on different threads.
    inline std::atomic<bool> visible{false};
    inline constexpr int utf16=0x200000;
}
