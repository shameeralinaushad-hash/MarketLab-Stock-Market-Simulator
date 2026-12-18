#pragma once

#include <string>

namespace marketlab
{
namespace ui
{

/// One lightweight, self-expiring notification shown in the top-right corner.
///
/// The type is SFML-free on purpose: lifetime and fade maths are simple state
/// that the headless tests can verify, while the screen only maps it to shapes.
struct Toast
{
    std::string message;
    std::string detail;
    bool error = false;
    float remaining = 0.0f; ///< seconds left before the toast disappears
    float duration = 0.0f;  ///< total lifetime, used for the fade curves

    bool visible() const { return remaining > 0.0f; }
};

/// Start (or replace) a toast. Replacing resets the timer so a new message is
/// never cut short by the previous one.
Toast showToast(std::string message, std::string detail, bool error, float duration = 3.6f);

/// Advance the toast clock. Expired toasts report `visible() == false` and are
/// cleared so nothing stale is drawn.
void advanceToast(Toast& toast, float deltaSeconds);

/// 0..1 opacity: quick fade in, longer fade out. Returns 0 when invisible.
float toastAlpha(const Toast& toast);

} // namespace ui
} // namespace marketlab
