#include "ui/screens/SettingsPage.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "domain/AccountState.hpp"
#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/Theme.hpp"
#include "ui/components/Button.hpp"

namespace marketlab
{
namespace ui
{
namespace screens
{

namespace
{

/// Design-unit spacing to physical pixels for the current DPI density.
float P(float designUnits)
{
    return draw::pixel(designUnits);
}

struct InfoLine
{
    std::string label;
    std::string value;
    sf::Color valueColor = theme::textSecondary;
};

void drawInfoCard(sf::RenderTarget& target, const Rect& rect, const UiFonts& fonts,
                  const std::string& title, const std::string& subtitle, sf::Color accent,
                  const std::vector<InfoLine>& lines)
{
    draw::panel(target, rect, theme::surface, theme::border, P(12.0f));

    // Small accent bar anchors the card's topic without adding a second panel.
    draw::roundedRect(target, {rect.x + P(16.0f), rect.y + P(18.0f), P(3.0f), P(16.0f)}, P(1.5f), accent);
    draw::textElided(target, fonts.semibold(), title, 13,
                     {rect.x + P(28.0f), rect.y + P(14.0f), rect.width - P(44.0f), P(20.0f)},
                     theme::textPrimary);
    draw::textElided(target, fonts.regular(), subtitle, 9,
                     {rect.x + P(28.0f), rect.y + P(34.0f), rect.width - P(44.0f), P(13.0f)},
                     theme::textMuted);

    draw::separator(target, rect.x + P(16.0f), rect.y + P(56.0f), rect.width - P(32.0f));

    const float valueWidth = (rect.width - P(32.0f)) * 0.56f;
    const float labelWidth = rect.width - P(32.0f) - valueWidth - P(12.0f);
    const float startY = rect.y + P(66.0f);

    // Spread the rows to fill whatever card height the window provides. Without
    // this the half-screen cards end with a large blank area at 1440x900.
    const float available = std::max(rect.bottom() - P(16.0f) - startY, P(1.0f));
    const float step = std::clamp(available / static_cast<float>(std::max<std::size_t>(
                                                   lines.size(), 1)),
                                  P(20.0f), P(44.0f));

    float y = startY;
    for (const InfoLine& line : lines)
    {
        draw::textElided(target, fonts.regular(), line.label, 9,
                         {rect.x + P(16.0f), y, labelWidth, P(14.0f)}, theme::textMuted);
        draw::textElided(target, fonts.medium(), line.value, 9,
                         {rect.x + P(16.0f) + labelWidth + P(12.0f), y, valueWidth, P(14.0f)},
                         line.valueColor, draw::HAlign::Right);
        y += step;
    }
}

void drawUpdatePanel(sf::RenderTarget& target, const SettingsLayout& layout, const UiFonts& fonts,
                     const AppUiState& state)
{
    const Rect& panel = layout.updatePanel;
    draw::panel(target, panel, theme::surface, theme::border, P(12.0f));

    draw::roundedRect(target, {panel.x + P(16.0f), panel.y + P(18.0f), P(3.0f), P(16.0f)},
                      P(1.5f), theme::accent);
    const float textWidth = std::max(P(80.0f),
                                     layout.updateButton.x - panel.x - P(44.0f));
    draw::textElided(target, fonts.semibold(), "Market data updates", 13,
                     {panel.x + P(28.0f), panel.y + P(9.0f), textWidth, P(20.0f)},
                     theme::textPrimary);

    std::string detail;
    sf::Color detailColor = theme::textMuted;
    switch (state.marketUpdatePhase)
    {
    case MarketUpdatePhase::Idle:
        detail = "Run scripts/download_market_data.py on demand, then reload every quote.";
        break;
    case MarketUpdatePhase::Running:
        detail = "Downloading the latest daily closes from Yahoo Finance...";
        detailColor = theme::accent;
        break;
    case MarketUpdatePhase::Succeeded:
        detail = state.marketUpdateDetail.empty() ? "Market data reloaded."
                                                  : state.marketUpdateDetail;
        detailColor = theme::positive;
        break;
    case MarketUpdatePhase::Failed:
        detail = state.marketUpdateDetail.empty()
                     ? "The update failed. See the console for details."
                     : state.marketUpdateDetail;
        detailColor = theme::negative;
        break;
    }

    draw::textElided(target, fonts.regular(), detail, 9,
                     {panel.x + P(28.0f), panel.y + P(31.0f), textWidth, P(14.0f)},
                     detailColor);

    const bool running = state.marketUpdatePhase == MarketUpdatePhase::Running;
    components::drawButton(target, layout.updateButton, fonts,
                           running ? "DOWNLOADING..." : "DOWNLOAD LATEST DATA",
                           components::ButtonStyle::Primary,
                           state.hoveredControl == TicketControl::UpdateMarketData, running, 9);
}

} // namespace

void drawSettingsPage(sf::RenderTarget& target, const SettingsLayout& layout, const UiFonts& fonts,
                      const DashboardModel& model, const AppUiState& state)
{
    std::vector<InfoLine> application = {
        {"Application", "MarketLab", theme::textPrimary},
        {"Version", "0.4.0", theme::textSecondary},
        {"Built with", "C++17 + SFML 3", theme::textSecondary},
        {"Theme", "Light, high contrast", theme::textSecondary},
        {"Fonts", "Noto Sans (SIL OFL 1.1)", theme::textSecondary},
        {"Runtime", "Offline; on-demand refresh", theme::textSecondary},
        {"Account currency", "USD", theme::textSecondary},
    };

    std::vector<InfoLine> market = {
        {"Snapshot", model.asOfDate.empty() ? "Not available" : formatDateLong(model.asOfDate),
         theme::warning},
        {"Instruments", std::to_string(model.instrumentCount) + " total", theme::textSecondary},
        {"Stocks", std::to_string(model.stockCount) + " tradable", theme::textSecondary},
        {"Commodities", std::to_string(model.commodityCount) + " tradable", theme::textSecondary},
        {"Indices", std::to_string(model.indexCount) + ", display-only", theme::warning},
        {"Daily closes", std::to_string(model.priceRecordCount), theme::textSecondary},
        {"Coverage", "Six months of sessions", theme::textSecondary},
        {"Execution price", "Latest historical close", theme::textSecondary},
    };

    std::vector<InfoLine> account = {
        {"Starting balance", formatMoney(kStartingCash), theme::textPrimary},
        {"Available cash", formatMoney(model.account.cash), theme::textSecondary},
        {"Portfolio equity", formatMoney(model.account.equity), theme::textSecondary},
        {"Open positions", std::to_string(model.account.positionCount), theme::textSecondary},
        {"Transactions", std::to_string(model.account.tradeCount), theme::textSecondary},
        {"Order type", "Market only, whole units", theme::textSecondary},
        {"Short selling", "Not supported", theme::textSecondary},
    };

    std::vector<InfoLine> safety = {
        {"Account files", "data/user/*.csv", theme::textSecondary},
        {"Save policy", "After every trade + exit", theme::textSecondary},
        {"Write safety", "Temp file + atomic rename", theme::textSecondary},
        {"Load safety", "Corrupt files are never overwritten", theme::positive},
        {"Simulation only", "No real orders, margin or shorting", theme::warning},
        {"Backups", "Copy data/user before resetting", theme::textSecondary},
        {"Reset account", "Delete data/user/*.csv", theme::textSecondary},
    };

    drawUpdatePanel(target, layout, fonts, state);
    drawInfoCard(target, layout.cards[0], fonts, "Application",
                 "Paper trading terminal", theme::accent, application);
    drawInfoCard(target, layout.cards[1], fonts, "Market data",
                 "Historical snapshot used for every quote", theme::warning, market);
    drawInfoCard(target, layout.cards[2], fonts, "Virtual account",
                 "Fixed rules keep the simulation honest", theme::positive, account);
    drawInfoCard(target, layout.cards[3], fonts, "Data & safety",
                 "How this session is stored", theme::accent, safety);
}

} // namespace screens
} // namespace ui
} // namespace marketlab
