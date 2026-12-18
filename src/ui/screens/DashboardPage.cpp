#include "ui/screens/DashboardPage.hpp"

#include <string>

#include "domain/AccountState.hpp"
#include "ui/Formatting.hpp"
#include "ui/Movement.hpp"
#include "ui/Theme.hpp"
#include "ui/components/ChartPanel.hpp"
#include "ui/components/IndexPanel.hpp"
#include "ui/components/MarketTable.hpp"
#include "ui/components/MetricCard.hpp"
#include "ui/components/PortfolioPreview.hpp"

namespace marketlab
{
namespace ui
{
namespace screens
{

namespace
{

std::string positionCaption(std::size_t positions)
{
    if (positions == 0)
    {
        return "No open positions";
    }
    return std::to_string(positions) + (positions == 1 ? " open position" : " open positions");
}

} // namespace

void drawAccountCards(sf::RenderTarget& target, const Rect* cards, const UiFonts& fonts,
                      const AccountSummary& account)
{
    components::MetricCardData data[kMetricCardCount];

    data[0].label = "TOTAL EQUITY";
    data[0].value = formatMoney(account.equity);
    data[0].caption = "Cash plus holdings at close";
    data[0].valueColor = theme::textPrimary;
    data[0].captionColor = theme::textMuted;
    data[0].icon = components::MetricIcon::Equity;
    data[0].positiveTrend = account.totalPnL >= 0.0;

    data[1].label = "AVAILABLE CASH";
    data[1].value = formatMoney(account.cash);
    data[1].caption = account.cash >= kStartingCash
                           ? "Full USD 100,000 balance"
                           : "Available for future trades";
    data[1].valueColor = theme::textPrimary;
    data[1].captionColor = theme::textMuted;
    data[1].icon = components::MetricIcon::Cash;

    data[2].label = "INVESTED VALUE";
    data[2].value = formatMoney(account.invested);
    data[2].caption = positionCaption(account.positionCount);
    data[2].valueColor = theme::textPrimary;
    data[2].captionColor = theme::textMuted;
    data[2].icon = components::MetricIcon::Invested;

    data[3].label = "TOTAL PROFIT / LOSS";
    data[3].value = formatSignedMoney(account.totalPnL);
    data[3].caption = formatSignedPercent(account.returnPercent) + " vs starting cash";
    data[3].valueColor = movementColor(account.totalPnL, theme::textPrimary);
    data[3].captionColor = movementColor(account.totalPnL, theme::textPrimary);
    data[3].icon = components::MetricIcon::ProfitLoss;
    data[3].positiveTrend = account.totalPnL >= 0.0;

    for (int i = 0; i < kMetricCardCount; ++i)
    {
        components::drawMetricCard(target, cards[i], fonts, data[i]);
    }
}

void drawDashboardPage(sf::RenderTarget& target, const DashboardLayout& dashboard,
                       const UiFonts& fonts, const DashboardModel& model, int hoveredRow)
{
    drawAccountCards(target, dashboard.cards, fonts, model.account);
    components::drawMarketTable(target, dashboard, fonts, model, hoveredRow);
    components::drawChartPanel(target, dashboard.chartPanel, fonts, model.chart);
    components::drawPortfolioPreview(target, dashboard.portfolioPanel, fonts, model);
    components::drawIndexPanel(target, dashboard.indexPanel, fonts, model);
}

} // namespace screens
} // namespace ui
} // namespace marketlab
