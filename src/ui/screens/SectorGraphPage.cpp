#include "ui/screens/SectorGraphPage.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "ui/Draw.hpp"
#include "ui/Formatting.hpp"
#include "ui/SectorStyle.hpp"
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

struct ListColumns
{
    Rect sector;
    Rect symbol;
    Rect company;
};

ListColumns listColumnsFor(const Rect& row)
{
    const float left = row.x + P(12.0f);
    const float width = row.width - P(24.0f);

    ListColumns columns;
    columns.sector = {left, row.y, width * 0.28f, row.height};
    columns.symbol = {left + width * 0.30f, row.y, width * 0.14f, row.height};
    columns.company = {left + width * 0.46f, row.y, width * 0.54f, row.height};
    return columns;
}

std::string joinSymbols(const std::vector<std::string>& symbols)
{
    std::string joined;
    for (std::size_t i = 0; i < symbols.size(); ++i)
    {
        if (i > 0)
        {
            joined += ", ";
        }
        joined += symbols[i];
    }
    return joined;
}

const char* traversalHeading(SectorTraversal traversal)
{
    switch (traversal)
    {
    case SectorTraversal::Neighbors:
        return "Direct neighbors";
    case SectorTraversal::BreadthFirst:
        return "Breadth-first (BFS)";
    case SectorTraversal::DepthFirst:
        return "Depth-first (DFS)";
    }
    return "Direct neighbors";
}

const char* traversalHint(SectorTraversal traversal)
{
    switch (traversal)
    {
    case SectorTraversal::Neighbors:
        return "Selected instrument plus adjacent peers";
    case SectorTraversal::BreadthFirst:
        return "Queue order, neighbors in adjacency order";
    case SectorTraversal::DepthFirst:
        return "Recursive visit, adjacency order";
    }
    return "";
}

void drawTabs(sf::RenderTarget& target, const SectorGraphLayout& layout, const UiFonts& fonts,
              const AppUiState& state)
{
    const char* labels[kSectorTabCount] = {"GRAPH", "SECTOR LIST"};
    for (int i = 0; i < kSectorTabCount; ++i)
    {
        const bool active = static_cast<int>(state.sectorView) == i;
        components::drawButton(target, layout.tabs[i], fonts, labels[i],
                               active ? components::ButtonStyle::Primary
                                      : components::ButtonStyle::Neutral,
                               state.hoveredSectorTab == i, false, 8);
    }
}

void drawGraphView(sf::RenderTarget& target, const SectorGraphLayout& layout, const UiFonts& fonts,
                   const DashboardModel& model, const AppUiState& state)
{
    const Rect& canvas = layout.graphCanvas;
    draw::roundedRect(target, {canvas.x - P(2.0f), canvas.y - P(2.0f), canvas.width + P(4.0f),
                               canvas.height + P(4.0f)},
                      P(11.0f), theme::border);
    draw::roundedRect(target, canvas, P(10.0f), theme::chartBackground);

    const SectorGraphModel& graph = model.sectorGraph;
    const std::size_t nodeCount = graph.nodes.size();
    if (!model.marketLoaded || nodeCount == 0)
    {
        draw::text(target, fonts.regular(), "No sector graph data loaded", 10, canvas,
                   theme::textDim, draw::HAlign::Center, draw::VAlign::Middle);
        return;
    }

    std::vector<bool> highlighted(nodeCount, false);
    for (const int index : graph.highlighted)
    {
        if (index >= 0 && index < static_cast<int>(nodeCount))
        {
            highlighted[static_cast<std::size_t>(index)] = true;
        }
    }
    int selectedIndex = -1;
    for (std::size_t i = 0; i < nodeCount; ++i)
    {
        if (graph.nodes[i].symbol == graph.selectedSymbol)
        {
            selectedIndex = static_cast<int>(i);
            break;
        }
    }

    // --- Edges -------------------------------------------------------------
    for (const SectorEdgeModel& edge : graph.edges)
    {
        if (edge.a < 0 || edge.b < 0 || edge.a >= static_cast<int>(nodeCount) ||
            edge.b >= static_cast<int>(nodeCount))
        {
            continue;
        }
        const SectorNodeModel& first = graph.nodes[static_cast<std::size_t>(edge.a)];
        const SectorNodeModel& second = graph.nodes[static_cast<std::size_t>(edge.b)];
        const bool active = highlighted[static_cast<std::size_t>(edge.a)] &&
                            highlighted[static_cast<std::size_t>(edge.b)];
        const SectorPalette palette = sectorPalette(first.sector);
        const sf::Color color = active ? tintOf(palette.accent, 190) : theme::border;
        draw::polyline(target,
                       {sectorNodeCenter(canvas, first), sectorNodeCenter(canvas, second)},
                       color, active ? 1.8f : 1.2f);
    }

    // --- Nodes -------------------------------------------------------------
    const float radius = sectorNodeRadius();
    for (std::size_t i = 0; i < nodeCount; ++i)
    {
        const SectorNodeModel& node = graph.nodes[i];
        const sf::Vector2f center = sectorNodeCenter(canvas, node);
        const SectorPalette palette = sectorPalette(node.sector);
        const bool active = highlighted[i];
        const bool selected = static_cast<int>(i) == selectedIndex;
        const bool hovered = state.hoveredSectorNode == static_cast<int>(i);

        if (selected)
        {
            sf::CircleShape ring(radius + P(4.0f));
            ring.setOrigin({radius + P(4.0f), radius + P(4.0f)});
            ring.setPosition(center);
            ring.setFillColor(sf::Color::Transparent);
            ring.setOutlineThickness(P(2.0f));
            ring.setOutlineColor(palette.accent);
            target.draw(ring);
        }
        else if (hovered)
        {
            sf::CircleShape ring(radius + P(3.0f));
            ring.setOrigin({radius + P(3.0f), radius + P(3.0f)});
            ring.setPosition(center);
            ring.setFillColor(sf::Color::Transparent);
            ring.setOutlineThickness(P(1.6f));
            ring.setOutlineColor(tintOf(palette.accent, 170));
            target.draw(ring);
        }

        sf::CircleShape circle(radius);
        circle.setOrigin({radius, radius});
        circle.setPosition(center);
        if (active)
        {
            circle.setFillColor(palette.accent);
            circle.setOutlineThickness(P(1.4f));
            circle.setOutlineColor(palette.accent);
        }
        else
        {
            circle.setFillColor(palette.soft);
            circle.setOutlineThickness(P(1.2f));
            circle.setOutlineColor(tintOf(palette.accent, 170));
        }
        target.draw(circle);

        // The ticker sits under the circle on a small canvas-coloured chip so it
        // stays legible over the chords when the vertex is on the top half.
        const float labelWidth =
            std::min(P(52.0f),
                     draw::measureTextWidth(
                         selected ? fonts.semibold() : fonts.medium(), node.symbol, 7) +
                         P(6.0f));
        const Rect labelArea{center.x - labelWidth * 0.5f, center.y + radius + P(2.0f),
                             labelWidth, P(13.0f)};
        draw::roundedRect(target, labelArea, P(4.0f), theme::chartBackground);
        const sf::Color labelColor =
            active || selected ? palette.accent : theme::textSecondary;
        draw::textElided(target, selected ? fonts.semibold() : fonts.medium(), node.symbol, 7,
                         labelArea, labelColor, draw::HAlign::Center, draw::VAlign::Middle);
    }

    // --- Footer ------------------------------------------------------------
    const Rect& footer = layout.graphFooter;
    sf::CircleShape dot(P(2.2f));
    dot.setOrigin({P(2.2f), P(2.2f)});
    dot.setPosition({footer.x + P(4.0f), footer.centerY()});
    dot.setFillColor(theme::accent);
    target.draw(dot);

    draw::textElided(target, fonts.regular(),
                     "Click a node to select - filled nodes are the active traversal order", 8,
                     {footer.x + P(12.0f), footer.y, footer.width - P(150.0f), footer.height},
                     theme::textDim);
    draw::text(target, fonts.regular(),
               std::to_string(graph.vertexCount) + " nodes - " +
                   std::to_string(graph.edgeCount) + " edges",
               8, {footer.right() - P(140.0f), footer.y, P(140.0f), footer.height},
               theme::textDim, draw::HAlign::Right);
}

void drawListView(sf::RenderTarget& target, const SectorGraphLayout& layout, const UiFonts& fonts,
                  const DashboardModel& model, const AppUiState& state)
{
    const ListColumns header = listColumnsFor(layout.listHeader);
    draw::text(target, fonts.medium(), "SECTOR", 8,
               {header.sector.x, header.sector.y, header.sector.width, header.sector.height},
               theme::textDim);
    draw::text(target, fonts.medium(), "TICKER", 8,
               {header.symbol.x, header.symbol.y, header.symbol.width, header.symbol.height},
               theme::textDim);
    draw::text(target, fonts.medium(), "COMPANY", 8,
               {header.company.x, header.company.y, header.company.width, header.company.height},
               theme::textDim);

    const std::vector<SectorListRowModel>& rows = model.sectorGraph.listRows;
    const int itemCount = static_cast<int>(rows.size());
    if (itemCount == 0)
    {
        draw::text(target, fonts.regular(), "No tradable instruments in the sector graph", 10,
                   layout.listArea, theme::textDim, draw::HAlign::Center, draw::VAlign::Middle);
        return;
    }

    for (int visibleIndex = 0; visibleIndex < layout.listVisibleRows; ++visibleIndex)
    {
        const int dataIndex = state.sectorListScroll + visibleIndex;
        if (dataIndex >= itemCount)
        {
            break;
        }

        const SectorListRowModel& row = rows[static_cast<std::size_t>(dataIndex)];
        const Rect rowRect{layout.listArea.x,
                           layout.listArea.y + static_cast<float>(visibleIndex) *
                                                   layout.listRowHeight,
                           layout.listArea.width - P(8.0f), layout.listRowHeight};
        const ListColumns columns = listColumnsFor(rowRect);

        if (state.hoveredSectorListRow == visibleIndex)
        {
            draw::roundedRect(target, rowRect, P(7.0f), theme::surfaceHover);
        }

        const float preferred = sectorTagWidth(fonts.medium(), row.sector);
        const float tagWidth = std::min(preferred, std::max(P(28.0f), columns.sector.width - P(4.0f)));
        const Rect tag{columns.sector.x, rowRect.y + rowRect.height * 0.5f - P(8.0f), tagWidth,
                       P(16.0f)};
        drawSectorTag(target, fonts, row.sector, tag);

        draw::text(target, fonts.semibold(), row.symbol, 10,
                   {columns.symbol.x, rowRect.y, columns.symbol.width, rowRect.height},
                   theme::textPrimary, draw::HAlign::Left, draw::VAlign::Middle);
        draw::textElided(target, fonts.regular(), row.name, 9,
                         {columns.company.x, rowRect.y, columns.company.width, rowRect.height},
                         theme::textMuted, draw::HAlign::Left, draw::VAlign::Middle);

        if (visibleIndex > 0)
        {
            const bool newGroup = dataIndex > 0 &&
                                  rows[static_cast<std::size_t>(dataIndex - 1)].sector != row.sector;
            draw::separator(target, rowRect.x + P(10.0f), rowRect.y - P(1.0f),
                            rowRect.width - P(20.0f),
                            newGroup ? theme::border : theme::borderSoft);
        }
    }

    draw::scrollbar(target, layout.listArea, itemCount, layout.listVisibleRows,
                    state.sectorListScroll);

    const Rect& footer = layout.listFooter;
    draw::textElided(target, fonts.regular(),
                     std::to_string(itemCount) + " tradable instruments across " +
                         std::to_string(model.sectorGraph.groups.size()) + " sectors",
                     8, {footer.x, footer.y, footer.width - P(160.0f), footer.height},
                     theme::textDim);
    draw::text(target, fonts.regular(),
               itemCount > layout.listVisibleRows ? "Scroll to see every sector" : "All sectors visible",
               8, {footer.right() - P(160.0f), footer.y, P(160.0f), footer.height},
               theme::textDim, draw::HAlign::Right);
}

void drawSidePanel(sf::RenderTarget& target, const SectorGraphLayout& layout, const UiFonts& fonts,
                   const DashboardModel& model, const AppUiState& state)
{
    const Rect& side = layout.sidePanel;
    const SectorGraphModel& graph = model.sectorGraph;
    draw::panel(target, side, theme::surface, theme::border, P(12.0f));

    // --- Selected instrument ----------------------------------------------
    draw::roundedRect(target, {side.x + P(16.0f), side.y + P(18.0f), P(3.0f), P(16.0f)},
                      P(1.5f), theme::accent);
    draw::text(target, fonts.medium(), "SELECTED INSTRUMENT", 8,
               {side.x + P(28.0f), side.y + P(14.0f), side.width - P(44.0f), P(12.0f)},
               theme::textDim);
    draw::separator(target, side.x + P(16.0f), side.y + P(42.0f), side.width - P(32.0f));

    const std::string& symbol = graph.selectedSymbol;
    const float tagWidth =
        std::min(sectorTagWidth(fonts.medium(), graph.selectedSector),
                 std::max(P(40.0f), side.width * 0.46f));
    draw::textElided(target, fonts.semibold(), symbol, 16,
                     {side.x + P(16.0f), side.y + P(50.0f),
                      side.width - P(32.0f) - tagWidth - P(8.0f), P(22.0f)},
                     theme::textPrimary);
    if (!graph.selectedSector.empty())
    {
        const Rect tag{side.right() - P(16.0f) - tagWidth, side.y + P(53.0f), tagWidth, P(17.0f)};
        drawSectorTag(target, fonts, graph.selectedSector, tag);
    }

    draw::textElided(target, fonts.regular(),
                     graph.selectedName.empty() ? "Select a tradable instrument"
                                                : graph.selectedName,
                     9, {side.x + P(16.0f), side.y + P(74.0f), side.width - P(32.0f), P(14.0f)},
                     theme::textMuted);

    // --- Same-sector peers --------------------------------------------------
    draw::text(target, fonts.medium(), "SAME-SECTOR PEERS", 8,
               {side.x + P(16.0f), side.y + P(98.0f), side.width - P(32.0f), P(12.0f)},
               theme::textDim);
    std::vector<std::string> peerSymbols;
    for (const int index : graph.selectedNeighbors)
    {
        if (index >= 0 && index < static_cast<int>(graph.nodes.size()))
        {
            peerSymbols.push_back(graph.nodes[static_cast<std::size_t>(index)].symbol);
        }
    }
    const std::string peerText =
        graph.selectedSymbol.empty()
            ? std::string("None")
            : (peerSymbols.empty() ? std::string("None - singleton sector")
                                   : joinSymbols(peerSymbols));
    draw::textElided(target, fonts.regular(), peerText, 9,
                     {side.x + P(16.0f), side.y + P(112.0f), side.width - P(32.0f), P(14.0f)},
                     graph.selectedNeighbors.empty() ? theme::textMuted : theme::textSecondary);

    // --- Traversal controls -------------------------------------------------
    const char* labels[kSectorActionButtonCount] = {"NEIGHBORS", "BFS", "DFS"};
    for (int i = 0; i < kSectorActionButtonCount; ++i)
    {
        const bool active = static_cast<int>(state.sectorTraversal) == i;
        components::drawButton(target, layout.actionButtons[i], fonts, labels[i],
                               active ? components::ButtonStyle::Primary
                                      : components::ButtonStyle::Neutral,
                               state.hoveredSectorButton == i, false, 8);
    }

    const float sectionTop = layout.actionButtons[0].bottom() + P(16.0f);
    draw::separator(target, side.x + P(16.0f), sectionTop, side.width - P(32.0f));

    draw::text(target, fonts.semibold(), traversalHeading(graph.traversal), 11,
               {side.x + P(16.0f), sectionTop + P(12.0f), side.width - P(32.0f), P(16.0f)},
               theme::textPrimary);
    draw::textElided(target, fonts.regular(), traversalHint(graph.traversal), 8,
                     {side.x + P(16.0f), sectionTop + P(29.0f), side.width - P(32.0f), P(12.0f)},
                     theme::textMuted);

    const float listTop = sectionTop + P(48.0f);
    const float noteTop = side.bottom() - P(76.0f);
    const float rowHeight = P(27.0f);
    const int maxVisible =
        std::max(1, static_cast<int>((noteTop - P(8.0f) - listTop) / rowHeight));

    if (graph.traversalOrder.empty())
    {
        draw::text(target, fonts.regular(), "No traversal available", 9,
                   {side.x + P(16.0f), listTop, side.width - P(32.0f), P(14.0f)},
                   theme::textDim);
    }
    else
    {
        const SectorPalette palette = sectorPalette(graph.selectedSector);
        int shown = 0;
        for (std::size_t i = 0; i < graph.traversalOrder.size() &&
                                shown < maxVisible;
             ++i, ++shown)
        {
            const std::string& entry = graph.traversalOrder[i];
            const float y = listTop + static_cast<float>(i) * rowHeight;

            if (i == 0)
            {
                draw::roundedRect(target, {side.x + P(12.0f), y, side.width - P(24.0f), rowHeight},
                                  P(6.0f), theme::surfaceRaised);
            }

            sf::CircleShape dot(P(2.6f));
            dot.setOrigin({P(2.6f), P(2.6f)});
            dot.setPosition({side.x + P(22.0f), y + rowHeight * 0.5f});
            dot.setFillColor(palette.accent);
            target.draw(dot);

            draw::text(target, fonts.regular(), std::to_string(i + 1), 8,
                       {side.x + P(28.0f), y, P(18.0f), rowHeight}, theme::textDim,
                       draw::HAlign::Left, draw::VAlign::Middle);

            std::string name;
            for (const SectorNodeModel& node : graph.nodes)
            {
                if (node.symbol == entry)
                {
                    name = node.name;
                    break;
                }
            }
            draw::text(target, fonts.semibold(), entry, 9,
                       {side.x + P(48.0f), y, P(54.0f), rowHeight}, theme::textPrimary,
                       draw::HAlign::Left, draw::VAlign::Middle);
            draw::textElided(target, fonts.regular(), name, 8,
                             {side.x + P(104.0f), y,
                              side.width - P(120.0f), rowHeight},
                             theme::textMuted, draw::HAlign::Left, draw::VAlign::Middle);
        }

        if (static_cast<int>(graph.traversalOrder.size()) > shown)
        {
            draw::text(target, fonts.regular(),
                       "+" + std::to_string(graph.traversalOrder.size() - shown) + " more",
                       8, {side.x + P(16.0f), listTop + static_cast<float>(shown) * rowHeight,
                           side.width - P(32.0f), P(12.0f)},
                       theme::textDim);
        }
    }

    // --- Method note --------------------------------------------------------
    draw::separator(target, side.x + P(16.0f), noteTop, side.width - P(32.0f));
    draw::text(target, fonts.medium(), "HOW IT WORKS", 8,
               {side.x + P(16.0f), noteTop + P(8.0f), side.width - P(32.0f), P(12.0f)},
               theme::textDim);
    draw::textElided(target, fonts.regular(), "Edges join same-sector instruments.", 8,
                     {side.x + P(16.0f), noteTop + P(23.0f), side.width - P(32.0f), P(12.0f)},
                     theme::textMuted);
    draw::textElided(target, fonts.regular(), "BFS uses a queue; DFS recurses.", 8,
                     {side.x + P(16.0f), noteTop + P(37.0f), side.width - P(32.0f), P(12.0f)},
                     theme::textMuted);
    draw::textElided(target, fonts.regular(), "Both traverse in O(V + E).", 8,
                     {side.x + P(16.0f), noteTop + P(51.0f), side.width - P(32.0f), P(12.0f)},
                     theme::textMuted);
}

} // namespace

void drawSectorGraphPage(sf::RenderTarget& target, const SectorGraphLayout& layout,
                         const UiFonts& fonts, const DashboardModel& model,
                         const AppUiState& state)
{
    const Rect& panel = layout.panel;
    draw::panel(target, panel, theme::surface, theme::border, P(12.0f));

    const bool graphView = state.sectorView == SectorView::Graph;
    draw::text(target, fonts.semibold(), graphView ? "Sector graph" : "Sector list", 14,
               {panel.x + P(16.0f), panel.y + P(13.0f), panel.width - P(230.0f), P(20.0f)},
               theme::textPrimary);
    const std::string subtitle =
        graphView ? "Same-sector peers from SectorGraph: " +
                        std::to_string(model.sectorGraph.vertexCount) + " vertices"
                  : "Every tradable instrument with its sector tag";
    draw::textElided(target, fonts.regular(), subtitle, 9,
                     {panel.x + P(16.0f), panel.y + P(34.0f), panel.width - P(230.0f), P(13.0f)},
                     theme::textMuted);

    drawTabs(target, layout, fonts, state);

    if (graphView)
    {
        drawGraphView(target, layout, fonts, model, state);
    }
    else
    {
        drawListView(target, layout, fonts, model, state);
    }

    drawSidePanel(target, layout, fonts, model, state);
}

} // namespace screens
} // namespace ui
} // namespace marketlab
