// Headless tests for the toast lifetime state used by the Phase 7
// notifications. No SFML: the screen only maps this state to shapes.

#include <cmath>
#include <string>

#include "TestSupport.hpp"
#include "TestSuites.hpp"
#include "ui/Toast.hpp"

namespace marketlab
{
namespace test
{
namespace
{

bool near(float actual, float expected, float epsilon = 0.001f)
{
    return std::fabs(actual - expected) <= epsilon;
}

} // namespace

void runToastTests()
{
    std::cout << "\n[Suite] Toast notifications\n";

    // --- A fresh toast is invisible ---------------------------------------
    {
        const ui::Toast toast;
        check(!toast.visible(), "a default toast is invisible");
        check(near(ui::toastAlpha(toast), 0.0f), "an invisible toast has zero alpha");
    }

    // --- Showing a toast starts its timer ---------------------------------
    {
        ui::Toast toast = ui::showToast("Bought 2 shares of AAPL at $349.46", "Account saved", false,
                                        3.0f);
        check(toast.visible(), "a new toast is visible");
        check(near(toast.remaining, 3.0f) && near(toast.duration, 3.0f),
              "the toast starts with its full duration");
        check(toast.message.find("Bought") != std::string::npos, "the toast keeps the message");
        check(toast.detail == "Account saved", "the toast keeps the detail");
        check(!toast.error, "a success toast is not flagged as an error");

        ui::Toast failure = ui::showToast("Not enough cash", "", true);
        check(failure.error, "an error toast keeps its flag");
        check(near(failure.duration, 3.6f), "toasts default to a readable lifetime");
    }

    // --- Duration is clamped so a toast cannot flash instantly -------------
    {
        const ui::Toast toast = ui::showToast("Saved", "", false, 0.0f);
        check(toast.duration >= 0.1f && toast.remaining >= 0.1f,
              "a zero duration is clamped to a visible minimum");
    }

    // --- Advancing the clock counts down -----------------------------------
    {
        ui::Toast toast = ui::showToast("Sold 1 share of MSFT", "", false, 2.0f);
        ui::advanceToast(toast, 0.5f);
        check(near(toast.remaining, 1.5f), "advancing reduces the remaining time");
        check(toast.visible(), "the toast stays visible while time remains");

        ui::advanceToast(toast, 0.0f);
        check(near(toast.remaining, 1.5f), "a zero delta does not age the toast");
        ui::advanceToast(toast, -1.0f);
        check(near(toast.remaining, 1.5f), "a negative delta does not age the toast");
    }

    // --- Expiry clears the content ----------------------------------------
    {
        ui::Toast toast = ui::showToast("Order rejected", "Nothing was recorded", true, 1.0f);
        ui::advanceToast(toast, 1.5f);
        check(!toast.visible(), "a toast expires after its duration");
        check(toast.message.empty() && toast.detail.empty(), "an expired toast clears its text");
        check(near(ui::toastAlpha(toast), 0.0f), "an expired toast has zero alpha");
    }

    // --- Fade curve --------------------------------------------------------
    {
        ui::Toast toast = ui::showToast("Bought 1 share", "", false, 3.0f);
        check(near(ui::toastAlpha(toast), 0.0f), "the toast fades in from transparent");

        ui::advanceToast(toast, 0.14f);
        check(near(ui::toastAlpha(toast), 1.0f), "the toast is fully opaque after the fade-in");

        ui::advanceToast(toast, 1.5f);
        check(near(ui::toastAlpha(toast), 1.0f), "the toast stays opaque mid-life");

        ui::advanceToast(toast, 1.2f);
        const float fading = ui::toastAlpha(toast);
        check(fading > 0.0f && fading < 1.0f, "the toast fades out before expiring");
    }

    // --- A new notification replaces the old one --------------------------
    {
        ui::Toast toast = ui::showToast("First", "", false, 3.0f);
        ui::advanceToast(toast, 2.5f);
        toast = ui::showToast("Second", "detail", true, 3.0f);
        check(near(toast.remaining, 3.0f), "a replacement toast restarts the timer");
        check(toast.message == "Second" && toast.error, "a replacement toast carries its own text");
    }
}

} // namespace test
} // namespace marketlab
