#include "ui/Toast.hpp"

#include <algorithm>

namespace marketlab
{
namespace ui
{

namespace
{
constexpr float kFadeIn = 0.14f;
constexpr float kFadeOut = 0.45f;
} // namespace

Toast showToast(std::string message, std::string detail, bool error, float duration)
{
    Toast toast;
    toast.message = std::move(message);
    toast.detail = std::move(detail);
    toast.error = error;
    toast.duration = std::max(duration, 0.1f);
    toast.remaining = toast.duration;
    return toast;
}

void advanceToast(Toast& toast, float deltaSeconds)
{
    if (deltaSeconds <= 0.0f || !toast.visible())
    {
        return;
    }

    toast.remaining = std::max(0.0f, toast.remaining - deltaSeconds);
    if (toast.remaining <= 0.0f)
    {
        toast.message.clear();
        toast.detail.clear();
        toast.duration = 0.0f;
    }
}

float toastAlpha(const Toast& toast)
{
    if (!toast.visible() || toast.duration <= 0.0f)
    {
        return 0.0f;
    }

    const float elapsed = toast.duration - toast.remaining;
    const float fadeIn = std::min(1.0f, elapsed / kFadeIn);
    const float fadeOut = std::min(1.0f, toast.remaining / kFadeOut);
    return std::min(fadeIn, fadeOut);
}

} // namespace ui
} // namespace marketlab
