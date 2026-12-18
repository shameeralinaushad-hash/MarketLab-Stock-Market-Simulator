# Stock Market Simulator — Agent Execution Pack

A C++17 + SFML 3 desktop application for exploring 25 real US equities, 3 market indices and 3 commodities (gold, silver and crude oil), viewing historical prices, receiving explainable BUY / HOLD / SELL trend signals, and paper-trading with virtual USD.

## Read these documents in order

1. [`docs/PROJECT_PLAN.md`] — scope, requirements, acceptance criteria.
2. [`docs/ARCHITECTURE.md`] — modules, class responsibilities, data-structure design.
3. [`docs/UI_UX_SPEC.md`] — visual direction, screens, interaction behavior.
4. [`docs/DATA_AND_MARKET_FEED.md`] — selected tickers, real-data acquisition, CSV formats.
5. [`docs/IMPLEMENTATION_ROADMAP.md`] — implementation phases and task order.
6. [`docs/TEST_PLAN.md`] — required tests and evidence.
7. [`AGENT_INSTRUCTIONS.md`] — execution rules for the coding agent.
8. [AGENTS.md](AGENTS.md) — project state and verified commands.

## Non-negotiable project decisions

- C++17, SFML 3, CMake.
- The running application is offline-first. It reads local CSV files; the C++ code makes no network calls and needs no live quotes, APIs, database or accounts. The only download path is an explicit user action on Settings that launches the local Python downloader.
- Use actual historical daily closing prices downloaded from Yahoo Finance through the community `yfinance` Python package. Record the download date and source in a manifest. The package is intended for research/educational use; review Yahoo Finance terms before redistribution.
- Twenty-five equities and three commodities are searchable and paper-tradable. Three indices are visible for market context only.
- Implement the required linked list, hash table, binary search tree, binary decision tree, and sector graph manually. Do not substitute STL containers for the data structures being assessed.
- Keep business logic independent of SFML. The UI calls services; it must not implement trading rules.
- Start with a polished but achievable 2D dashboard. Do not add networking, authentication, candlesticks, technical-analysis libraries, or complex indicators.
- Market data is prepared by the Python downloader (yfinance + pandas) and can be refreshed on demand from Settings; the C++ code itself only reads the CSVs and never touches the network.

## Build

Verified on this machine. The project uses a self-contained toolchain in `.tools/` (git-ignored):

| Component | Version | Location |
|---|---|---|
| WinLibs MinGW-w64 (UCRT, POSIX threads) | GCC 14.2.0, Binutils 2.43.1 | `.tools/winlibs` |
| CMake / Ninja | 3.30.4 / 1.12.1 | `.tools/winlibs/bin` |
| SFML | 3.1.0 (`windows-gcc-14.2.0-mingw-64-bit`) | `.tools/sfml` |

From this directory:

```powershell
.\.tools\winlibs\bin\cmake.exe --preset portable-mingw-release
.\.tools\winlibs\bin\cmake.exe --build --preset portable-mingw-release
.\build\bin\MarketLab.exe
```

Run the executable from the repository root so relative `data/` paths resolve consistently. Output is `build/bin/MarketLab.exe`.

SFML and the C++ runtime are linked **statically** (`SFML_STATIC_LIBRARIES ON` plus `-static`), so the executable is a single self-contained file. It imports only Windows system libraries — `KERNEL32`, `USER32`, `GDI32`, `OPENGL32`, `WINMM`, `ADVAPI32`, and the UCRT `api-ms-win-crt-*` set. No SFML or MinGW DLLs are copied next to it.

### Toolchain requirement

The compiler must be a **UCRT** MinGW-w64 GCC 14.2.0 build, matching the runtime SFML 3.1.0's binaries were built against. MSVCRT-based toolchains such as w64devkit cannot link these archives: their `libstdc++` omits `std::codecvt<wchar_t, char, _Mbstatet>` and `std::basic_streambuf<char>::seekpos`, which SFML's objects reference, producing a wall of `undefined reference` errors.

### Windows Defender

Defender's real-time protection flags the small unsigned executable CMake builds while identifying the compiler and quarantines it, so configure fails with:
```
file STRINGS file ".../CMakeFiles/<ver>/CompilerIdCXX/a.exe" cannot be read.
```
The detection is a false positive (`Trojan:Win32/Ravartar!rfn`). Exclude the project folder once, in an elevated shell:
```powershell
Add-MpPreference -ExclusionPath 'C:\path\to\stock_market_simulator_plan'
```
Or via Windows Security → Virus & threat protection → Manage settings → Exclusions → Add an exclusion → Folder.

To use a different CMake/SFML installation, configure manually:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\path\to\SFML
cmake --build build
```

## Market data

The C++ application never makes network calls. Historical prices are prepared by the Python downloader, either from a terminal before running the app or on demand from **Settings → DOWNLOAD LATEST DATA**:

```powershell
python -m pip install yfinance pandas
python scripts/download_market_data.py
```

The script downloads about six months of daily bars for the 31 instruments in `data/market/instruments.csv`, keeps the `Close` column with `auto_adjust=True`,
drops rows with missing or non-positive values, sorts by symbol then ascending date, and writes:

- `data/market/prices.csv` — long format `symbol,date,close` (six decimals).
- `data/market/manifest.txt` — provider, retrieval timestamp, yfinance version,
  period, instrument count, tickers, and per-ticker date ranges and row counts.

It exits non-zero and writes no `prices.csv` if any ticker returns fewer than 90 valid rows. Prices are never invented: if the download fails, the app reports that market data is missing instead of showing fake quotes.

### On-demand refresh (Settings)

`services/MarketDataUpdater.{hpp,cpp}` runs `scripts/download_market_data.py` in a background thread as a hidden Windows process (`CreateProcessW` with `CREATE_NO_WINDOW`, stdout/stderr captured to a temp log, 180 s timeout; it probes `python`, `py -3` and `python3`). The SFML event loop never blocks: `Application::pollMarketUpdate()` checks for completion once per frame.

1. The script writes `prices.csv` and `manifest.txt` into a temporary staging folder containing a copy of `instruments.csv`, so the live market files stay untouched while it runs.
2. A temporary `MarketService` validates the staged folder. Only a valid snapshot is published — `prices.csv` and `manifest.txt` are copied to `.tmp` files and renamed over the live files; `instruments.csv` is never replaced.
3. `MarketService::load` parses into a fresh `MarketData` and swaps only on success, so a bad reload keeps the previous snapshot and indexes usable. After reloading, every screen refreshes; `TradingService` prices through the live `MarketService`, so equity and unrealized P/L update immediately while account files stay untouched.
4. Failures (missing Python, network error, fewer than 90 rows for a ticker, invalid staged CSV, timeout) are shown on the Settings strip and in a toast using the script's `ERROR:` line, and leave the current dataset intact.

The pure helpers (project-root discovery, command-line quoting, log summarising, staging, publication, non-destructive reload) are headless-tested; the suite never starts a real download.

The shipped snapshot currently holds 3,940 rows across 31 instruments (127–128 daily closes each, 2026-06-17 → 2026-12-17). Counts and the latest date shift whenever the downloader runs, so tests derive them from the loaded data.

## Tests

`MarketLabTests` is a console executable — no window, no SFML — so it can run anywhere:

```powershell
.\build\bin\MarketLabTests.exe
```

It prints one line per check plus a per-instrument summary table, and exits 0 when everything passes. Pass an alternative market directory as the first argument (`.\build\bin\MarketLabTests.exe path\to\data\market`) if needed.

The suite currently runs **1,008 checks** with 0 failures:
market-data (120), `MarketService` integration (56), `StockHashTable` (38),
`PriceBST` (51), `TradeLinkedList` (39), `SignalDecisionTree` (19),
`SectorGraph` (49), `TradingService` against real data (66),
`TradingService` with controllable execution prices (36), account
persistence (115), UI formatting/layout (162), the dashboard view model (93),
market search/sorting (18), trade-ticket validation/execution (48), persistence
after real paper trades (43), market-data updater (32) and toast notifications (23).

The market-data suite covers the real dataset (31 instruments, record counts,
chronological order, positive prices, ticker/history association) and
deliberately broken CSV fixtures (invalid dates, negative and non-numeric
prices, unknown symbols, duplicate dates, unsorted rows, quoted fields, missing
files, bad headers). The `TradingService` suites cover account initialisation,
successful and rejected buys/sells, insufficient cash, overselling, zero and
negative quantities, index and unknown-ticker rejection, weighted-average cost,
partial sales, realized profit, and unique/chronological transaction ids. The
second suite injects a `FixedPriceProvider` so two buys at different prices and a
partial sale at a third price run through the real `buy`/`sell` methods
(10 @ $100 + 10 @ $120 → 20 shares, $2,200 basis, $110 average; sell 5 @ $130 →
15 shares, $1,650 basis, $110 average, $100 realized).

The persistence suite creates accounts through the real `buy`/`sell` methods in
a temporary directory, saves them, and loads them into a brand-new
`TradingService` to simulate a restart. It covers first-time initialisation,
untouched accounts, different-price purchases, partial sales, exact cent
round-trips, restored cash/holdings/average cost/basis/P&L, transaction order,
continued trade ids, missing files, empty files, malformed records, invalid
quantities/prices/balances, unknown tickers and indices, a failed save that
leaves the previous files intact, and failed loads that leave a live account
untouched.

The two UI suites are headless because formatting, layout and the dashboard view
model contain no SFML types. They check money/percent/date formatting, rectangle
geometry and truncation, the 1440×900 and 1100×700 layouts for every page,
the 125% DPI density on a maximized 1920×1111 client (scaled sidebar, centred
and capped content column, whole-pixel edges) and the density clamp that keeps
the minimum window readable,
(positive sizes, no panel or control overlap, content inside the window, ordered
navigation and market rows, the sorted search row area, the ticket control
column, the portfolio/holdings header order, the settings update strip and card
grid, and clamping below the minimum), and a real dashboard model: the starting $100,000
account, all eight watchlist rows, the three indices, all 31 instruments with
their tradable/index/commodity flags, a 90-session chart, an off-watchlist and
an unknown symbol,
and an account after a real purchase (cash, equity, invested value, holdings,
cost basis, P/L and the chronological trade log).

The market search/sorting suite exercises the SFML-free `MarketFilters` helpers:
empty and trimmed queries, case-insensitive ticker and company-name matching,
indices staying searchable and marked display-only, no-match results, ticker and
both price orderings (missing data last, ties broken by ticker, stable across
calls), and sort labels. The trade-ticket suite covers `parseQuantity` (spaces,
leading sign, zero, empty, fractions, letters, overflow), every validation
message (unknown ticker, display-only index, zero/negative quantity, insufficient
cash, overselling with the maximum), the estimated total and available cash, a
successful buy and sell mapped onto the real `TradingService`, a provider refusal
surfaced as a ticket error, and rejected orders leaving cash, holdings and
history untouched.

The Phase 6 persistence suite performs real paper trades against a controllable
price provider, saves the account, reloads it, applies it to a fresh
`TradingService` and resumes trading, proving that cash, holdings, weighted
average cost, remaining basis, realized P/L, transaction ids, sides, fill prices
and chronological order all survive a restart.

## Data structures

All five assessed structures are hand-written under `src/structures/`; no STL container substitutes for them. Each owns its nodes through raw pointers or `std::unique_ptr`, deletes them in `clear()`/the destructor, and disables copying to keep ownership unambiguous.

| Structure | File | Purpose | Key operations |
|---|---|---|---|
| `StockHashTable` | `structures/StockHashTable.*` | Ticker → instrument index | separate chaining; polynomial hash; insert/update/find/remove |
| `PriceBST` | `structures/PriceBST.*` | Tradable stocks ordered by latest close | composite (price, ticker) key; insert/search/remove; in-order, reverse, range |
| `TradeLinkedList` | `structures/TradeLinkedList.*` | Chronological transaction log | append, find by id, remove, clear, newest-first view |
| `SignalDecisionTree` | `structures/SignalDecisionTree.*` | BUY / HOLD / SELL rule | explicit condition and leaf nodes; traversed with SMA5, SMA20, last close |
| `SectorGraph` | `structures/SectorGraph.*` | Same-sector relationships | adjacency lists; add vertex/edge; neighbours; BFS; DFS |

`MarketService` rebuilds the indexes on every load and exposes them through
`tickerIndex()`, `priceTree()`, `sectorGraph()`, `stocksByPrice()`,
`stocksInPriceRange()`, `sectorPeers()`, `sectorBreadthFirst()`,
`sectorDepthFirst()`, `simpleMovingAverage()` and `recommendation()`.

## Trading engine (Phase 3)

`TradingService` (`services/TradingService.*`) is a headless, SFML-independent
paper-trading account. It starts with **USD 100,000**, holds no shares, and never
lets cash go negative.

- `buy(symbol, quantity)` / `sell(symbol, quantity)` accept only whole shares,
  reject zero or negative quantities, unknown tickers and the three display-only
  indices, refuse to overspend or oversell, and return `false` without touching
  any state when validation fails.
- The execution price comes from an `IPriceProvider` (`services/PriceProvider.hpp`).
  The production constructor wraps a `MarketService` (latest historical close, a
  simulated price rather than a live quote); a second constructor accepts any
  provider, so tests choose the price deterministically. Repeated buys use **weighted-average
  cost**: `newAvg = (oldQty*oldAvg + newQty*price) / (oldQty + newQty)`;
  a partial sale reduces the quantity and cost basis proportionally while the
  average cost stays the same.
- Portfolio metrics: `getCash()`, `getEquity()` (cash + market value),
  `getRealizedPnL()`, `getUnrealizedPnL()`, `getTotalPnL()`; `holdings()` returns
  the per-ticker holdings. Money is rounded to two decimals (cents) at each
  step to avoid floating-point drift.
- Every successful trade is appended exactly once to the manual
  `TradeLinkedList` with a unique, increasing id and timestamp; failed attempts
  are never recorded.

## Account persistence (Phase 4)

The paper-trading account survives restarts. At startup the application loads
`data/user/` (beside `data/market/`); if no account exists it starts a fresh
`$100,000` account. On a normal window close it saves the account again. The
console reports which of the two happened and prints any persistence error.

Persistence is split into three layers:

- `domain/AccountState.hpp` — a plain snapshot (`cash`, `realizedPnL`,
  `nextTradeId`, holdings, trades). It contains no file handling and no trading
  rules.
- `persistence/AccountRepository.{hpp,cpp}` — converts that snapshot to and from
  three CSV files. It is the only new code that touches the filesystem.
- `TradingService::exportState()` / `applyState()` — copy between the live
  account and the snapshot. `applyState()` validates everything into local
  containers and only commits when every check passes, so a bad snapshot can
  never leave a half-restored portfolio.

### Files

All three files must exist and be valid together; the account is never partially
loaded.

`account.csv` — key/value account totals:

```csv
field,value
cash,98450
realized_pnl,100
next_trade_id,4
```

`holdings.csv` — one row per open position (quantity and cents values):

```csv
symbol,quantity,average_cost,total_cost
AAPL,15,110,1650
```

`trades.csv` — one row per transaction, oldest first:

```csv
id,timestamp,symbol,side,quantity,price,total
1,2026-12-08 15:18:30,AAPL,BUY,10,100,1000
2,2026-12-08 15:18:30,AAPL,BUY,10,120,1200
3,2026-12-08 15:18:30,AAPL,SELL,5,130,650
```

Numbers are written with the shortest fixed-notation text that parses back to
the identical `double`, so money is not lost and the files stay readable.

### Integrity rules

- **Validate before load.** Every field is range-checked; tickers must be
  tradable stocks (indices and unknown symbols are rejected); timestamps, sides,
  quantities, prices and totals are checked.
- **Replay before load.** The saved transactions are replayed with the same
  weighted-average rules as `TradingService`. Saved cash, realized P/L and
  holdings must match the replay exactly (within cents). This means the three
  files cannot be edited independently into an unreachable account.
- **No partial load.** Parsing and validation happen into a local snapshot; the
  caller's account is only replaced after the whole file set is valid.
- **Safe save.** Each file is written to `<name>.tmp` first. The real files are
  only renamed over after all three temporary files were written successfully.
  If any write fails, the temporary files are removed and the previous account is
  left untouched.
- **No silent reset.** If saved files exist but are corrupt or incomplete, the
  application reports the problem, runs a fresh session *without saving*, and
  leaves the damaged files in place for inspection.

A multi-file save is atomic per file but not across the three renames (the
standard library has no cross-file transaction). A crash between renames would
leave a mixed set, which the next load rejects rather than accepts silently.
Loading also requires the market snapshot, because ticker validation uses the
real instrument list.

## Dashboard UI (Phase 5)

`MarketLab.exe` opens on a light "paper terminal" dashboard. It starts near
1680×1040 (or the usable desktop, if smaller) and the minimum usable size is
1100×700. Every panel is recalculated from the current window dimensions on every
frame, and the Windows entry point opts into DPI awareness so text stays crisp on
scaled displays.

The layout is density-aware instead of bitmap-stretched: `computeUiScale` turns
the monitor DPI (1.0 at 96 DPI, 1.25 at 120 DPI) into a UI density between 1.0
and 1.5, capped so the logical window never drops below 1100×700. Layout
rectangles are multiplied by that density and snapped to whole pixels, text is
rasterized at `size × density` (with a small boost for 8-11 px labels), and
`draw::pixel()` scales radii, strokes, separators and icons. The content column
stops at 1240 design units and is centred, so an ultra-wide window gets balanced
margins instead of stretched panels.

### UI architecture

The window class stays thin:

- `src/app/Application.*` owns the SFML window, the event loop and the
  market/account lifecycle. It forwards each event to the dashboard screen and
  calls `render()`; it contains no layout or trading logic.
- `ui/screens/DashboardScreen.*` owns the fonts, hover/selection state and the
  dashboard view model, then calls the reusable components in a fixed order.
- `ui/DashboardModel.*` is an SFML-free snapshot of everything the screen draws:
  account summary, every market row (with sector, tradable and index flags), the
  selected chart series, the holdings preview, the full holdings table and the
  chronological trade log. `buildDashboardModel()` reads the real
  `MarketService` and `TradingService`.
- `ui/MarketFilters.*` (SFML-free) applies the Markets search and the ticker/price
  sort to the model rows, keeping unavailable instruments last.
- `ui/TradeTicket.*` (SFML-free) parses the quantity field, validates an order
  against the real account and market, and maps a confirmed order onto
  `TradingService::buy`/`sell`.
- `ui/Layout.*` computes every rectangle for a given window size and is also
  SFML-free, so the headless tests can prove that panels never overlap.
- `ui/Formatting.*` formats money, prices, percentages and dates consistently.
- `ui/Draw.*` provides the reusable drawing primitives: rounded panels, aligned
  and ellipsized text, pills, trend arrows, sparklines, thick polylines, area
  fills and scrollbars.
- `ui/components/` contains the visual pieces: `Sidebar`, `TopBar`, `Button`,
  `MetricCard`, `MarketTable`, `ChartPanel`, `PortfolioPreview` and `IndexPanel`.
- `ui/screens/` composes those pieces into pages: `DashboardScreen` is the shell
  (navigation, events, trade flow, immediate save) and dispatches to
  `DashboardPage`, `MarketsPage`, `PortfolioPage`, `HistoryPage` and
  `SettingsPage`.

`Theme.hpp` holds the light paper-terminal palette, `UiState.hpp` the navigation enum
and interaction state, and `UiFonts.*` the font loader.

### Connected data and visual behaviour

- **Account cards** — total equity, available cash, invested value and total
  profit/loss use the exact `TradingService` values. The captions show the
  starting-balance reference, the number of open positions and the return
  percentage; P/L is green, red or neutral.
- **Market overview** — AAPL, MSFT, NVDA, GOOGL, AMZN, TSLA, META and JPM each show the
  company name, latest historical close, movement versus the previous session
  and a 30-session sparkline. Clicking a row redraws the main chart for that
  stock. The panel carries a `HISTORICAL` badge and a “not live quotes” footer.
- **Main chart** — the selected stock’s last 90 closing prices drawn with SFML
  primitives, four horizontal grid lines with price labels, three date labels,
  an area fill and a marker on the latest observation. The line is green or red
  based on the selected period’s movement. The footer shows the real
  decision-tree signal (BUY/HOLD/SELL) and its explanation, plus the as-of date.
- **Portfolio preview** — real holdings with quantities, average cost, market value
  and unrealized P/L; a new account sees a friendly “No open positions” state.
- **Market indices** — ^IXIC, ^GSPC and ^DJI with their latest levels, movement
  and sparklines, explicitly marked display-only.
- **Navigation** — all six destinations are live: Dashboard, Markets,
  Portfolio, Trade History, Sector Graph and Settings share the sidebar, top bar
  and account state, so switching pages never loses a selection, a query or the account.
- **Shell** — the sidebar contains the brand mark, five destinations, a data
  snapshot (as-of date, instrument/row counts) and the version; the top bar
  contains the page title, the live search field, historical-data status and the
  paper-account chip.

All prices come from `data/market/prices.csv`; the dashboard never invents a
quote or a portfolio value, and it makes no network request. The only way new
prices arrive is the explicit **DOWNLOAD LATEST DATA** action on Settings, which
runs the local Python script in the background and reloads the validated result.

### Font

The UI bundles **Noto Sans** (Regular, Medium, SemiBold) under `assets/fonts/`.
It is licensed under the **SIL Open Font License 1.1**; the full text is in
`assets/fonts/OFL.txt`. The files were downloaded from the
[notofonts/noto-fonts](https://github.com/notofonts/noto-fonts) repository
(`hinted/ttf/NotoSans/`). If the asset folder is missing, the loader falls back
to Segoe UI or Arial; if no font exists at all, the console reports the reason
and the window still opens.

### Verified behaviour

- A fresh account shows **$100,000.00** cash, **$0.00** invested, **$0.00** P/L
  and the empty portfolio state.
- A restored account with 15 AAPL shares at a $110 average showed
  **$103,691.90** equity, **$98,450.00** cash, **$5,241.90** invested,
  **+$3,691.90** total P/L and **+$3,591.90** unrealized P/L in the preview.
- Navigation and market-row selection were exercised with real clicks; the
  chart switched from AAPL to NVDA, and every page opened correctly.
- The window was resized from the initial 1680×1040 to the 1100×700 minimum;
  panels, rows and labels reflowed without overlap and the density dropped back
  to 1.0 so the layout never fell below its design minimum. At the minimum height
  the market rows switch to a compact single-line form so ticker, name, price and
  change still fit, and the dashboard shows the rows that fit instead of
  clipping.
- A deliberately corrupt `trades.csv` was reported on the console, the saved
  files kept their hash, the session stayed fresh, and the top bar switched to
  the red “Account not saved” warning.

## Trading UI (Phase 6)

The four remaining destinations are functional. Every price shown is still a
historical closing price from `data/market/prices.csv`, always labelled
`HISTORICAL` with the snapshot date; nothing is live and no value is invented.

### Markets

- A live search box filters the instrument list by ticker **or** company name,
  case-insensitively and with surrounding spaces trimmed; a small cross clears it.
- Three sort buttons order the list by ticker (A–Z), price (low) or price (high);
  instruments without data stay last and ties fall back to the ticker.
- Selecting a row redraws the chart, the latest close, the change versus the
  previous session and the decision-tree BUY/HOLD/SELL signal with its
  explanation. The three indices are searchable and selectable but marked
  `INDEX`, gold/silver/oil are marked `COMMODITY`, and the ticket refuses the
  indices.
- The list scrolls with the mouse wheel and shows “Scroll – N instruments” /
  “N instruments” in its footer.

### Buy/sell ticket

- The ticket shows the ticker and company, the latest historical execution price
  and as-of date, the current holding, a quantity field with − / + steppers, the
  estimated total and the available cash.
- BUY or SELL first validates the order (whole units, positive quantity, known
  tradable ticker, enough cash or units) and opens a confirmation summary with
  `CONFIRM BUY`/`CANCEL`. `Enter` confirms, `Escape` cancels, `Tab` moves between
  the search field and the quantity box.
- Validation and execution both go through the existing `TradingService`; the UI
  contains no trading rules. Rejections show a specific red message plus “Nothing
  was recorded.”
- After a successful fill the account cards, holdings and history refresh, the
  ticket shows the trade and the save result, and the account is written to
  `data/user/` immediately (on top of the save-on-exit).

### Portfolio, history and settings

- **Portfolio** — the account cards, a performance strip (realized, unrealized,
  total P/L and return versus start) and a holdings table with instrument,
  quantity, average cost, remaining cost basis, last price, market value and
  unrealized P/L, plus a “Browse markets” empty state.
- **Trade History** — every transaction oldest-first with id, timestamp, ticker,
  BUY/SELL pill, quantity, execution price and total, coloured by side, plus an
  empty state pointing back to Markets.
- **Settings** — four information cards: the application identity, the account
  (starting balance, cash, equity, positions, transactions), the data snapshot
  (source, as-of date, instrument/row counts, “not live”) and the phase/asset
  information. There is nothing to configure, by design.

Tables on the Portfolio and Trade History pages scroll with the mouse wheel and
clamp at the ends; the ticket, chart and every table keep their spacing at the
1100×700 minimum size.

## Code layout

```text
src/
├── main.cpp                      entry point (DPI-aware on Windows)
├── app/Application.*             SFML window, event loop, account lifecycle
├── domain/Instrument.hpp         instrument metadata + price history
├── domain/PricePoint.hpp         one date/close observation
├── domain/Signal.hpp             BUY / HOLD / SELL result
├── domain/Trade.hpp              transaction record
├── domain/Holding.hpp            one open position
├── domain/AccountState.hpp       serialisable account snapshot
├── persistence/CsvMarketRepository.*  reads instruments.csv and prices.csv
├── persistence/AccountRepository.*    reads/writes data/user account files
├── services/MarketService.*      lookup, ordering, sectors, signals (no SFML)
├── services/PriceProvider.hpp    IPriceProvider + MarketService adapter
├── services/TradingService.*     virtual account, buy/sell, portfolio (no SFML)
├── structures/                   the five assessed data structures
│   ├── StockHashTable.*
│   ├── PriceBST.*
│   ├── TradeLinkedList.*
│   ├── SignalDecisionTree.*
│   └── SectorGraph.*
├── ui/
│   ├── Theme.hpp                 light paper-terminal palette
│   ├── UiState.hpp               navigation enum + interaction state
│   ├── UiFonts.*                 bundled font loading + system fallback
│   ├── Formatting.*              money / percent / date formatting (no SFML)
│   ├── Layout.*                  responsive rectangles for every page (no SFML)
│   ├── DashboardModel.*          account/market/holdings/trades view model (no SFML)
│   ├── MarketFilters.*           search + sort for the Markets list (no SFML)
│   ├── TradeTicket.*             quantity parsing, validation, execution (no SFML)
│   ├── Draw.*                    panels, text, pills, sparklines, charts, scrollbars
│   ├── components/               Sidebar, TopBar, Button, MetricCard, MarketTable,
│   │                             ChartPanel, PortfolioPreview, IndexPanel
│   └── screens/                  DashboardScreen (shell) + DashboardPage,
│                                 MarketsPage, PortfolioPage, HistoryPage,
│                                 SettingsPage
└── util/TextUtils.hpp            trim / uppercase helpers
assets/fonts/                     bundled Noto Sans + OFL.txt
tests/
├── TestSupport.hpp               shared pass/fail counters
├── TestSuites.hpp                suite declarations
├── FixedPriceProvider.hpp        controllable price source for tests
├── test_main.cpp                 runs every suite
├── test_market_data.cpp
├── test_market_service.cpp
├── test_hash_table.cpp
├── test_price_bst.cpp
├── test_trade_linked_list.cpp
├── test_decision_tree.cpp
├── test_sector_graph.cpp
├── test_trading_service.cpp
├── test_account_repository.cpp
├── test_ui_layout.cpp            formatting + responsive layout
├── test_dashboard_model.cpp      real-data dashboard view model
├── test_market_filters.cpp       search + sort helpers
├── test_trade_ticket.cpp         ticket validation + execution
└── test_trade_persistence.cpp    save/reload after real trades
```

`marketlab_core` is a static library holding the services, persistence,
structures and the SFML-free UI code (the dashboard model, formatting, layout,
filters and trade ticket). The SFML drawing layer (`ui/Draw.*`, `ui/UiFonts.*`,
`ui/components`, `ui/screens`) is compiled only into `MarketLab.exe`, which keeps
`MarketLabTests` headless.

## Current status

Phases 0–6 are implemented and verified. The dashboard, Markets, Portfolio,
Trade History and Settings screens are all functional; search, sorting, the
buy/sell ticket with validation and confirmation, immediate persistence after a
fill, and the empty states are in place, and the headless suite passes 938 checks
with 0 failures.

Runtime-generated account files are not committed: `data/user/` contains only
`README.txt` until the application saves an account for the first time.
