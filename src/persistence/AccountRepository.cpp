#include "persistence/AccountRepository.hpp"

#include <cctype>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "domain/AccountState.hpp"
#include "domain/Holding.hpp"
#include "domain/Trade.hpp"
#include "util/TextUtils.hpp"

namespace marketlab
{

namespace
{

namespace fs = std::filesystem;

/// All persisted money is rounded to cents, exactly like TradingService.
double roundCents(double value)
{
    return std::round(value * 100.0) / 100.0;
}

/// Differences below two cents are treated as rounding noise, not corruption.
constexpr double moneyEpsilon = 0.02;

bool nearlyEqual(double a, double b)
{
    return std::fabs(a - b) <= moneyEpsilon;
}

/// Split one comma-separated line into trimmed fields.
std::vector<std::string> splitCsvLine(const std::string& line)
{
    std::vector<std::string> fields;
    std::string field;
    for (const char character : line)
    {
        if (character == ',')
        {
            fields.push_back(trim(field));
            field.clear();
        }
        else
        {
            field += character;
        }
    }
    fields.push_back(trim(field));
    return fields;
}

/// Shortest text for a double that still parses back to the identical value.
///
/// `std::to_chars` avoids the long "349.46000000000004" strings that fixed
/// precision produces. The `fixed` format keeps the files readable
/// (`100000`, `349.46`) instead of scientific notation, while still choosing
/// the fewest digits that round-trip exactly.
std::string formatDouble(double value)
{
    char buffer[64];
    const std::to_chars_result result =
        std::to_chars(buffer, buffer + sizeof(buffer), value, std::chars_format::fixed);
    if (result.ec != std::errc())
    {
        return "0";
    }
    return std::string(buffer, result.ptr);
}

bool parseDouble(const std::string& text, double& out)
{
    if (text.empty()) return false;
    double value = 0.0;
    const std::from_chars_result result =
        std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size())
    {
        return false;
    }
    if (!std::isfinite(value)) return false;
    out = value;
    return true;
}

bool parseLongLong(const std::string& text, long long& out)
{
    if (text.empty()) return false;
    long long value = 0;
    const std::from_chars_result result =
        std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc() || result.ptr != text.data() + text.size())
    {
        return false;
    }
    out = value;
    return true;
}

bool parseInt(const std::string& text, int& out)
{
    long long value = 0;
    if (!parseLongLong(text, value)) return false;
    if (value < 0 || value > 2147483647LL) return false;
    out = static_cast<int>(value);
    return true;
}

/// Tickers are letters/digits with the few separators our market data uses:
/// '.' and '-' for share classes, '^' for indices and '=' for futures such as
/// "GC=F" (gold) or "CL=F" (crude oil).
bool isValidTickerFormat(const std::string& symbol)
{
    if (symbol.empty() || symbol.size() > 16) return false;
    for (const char character : symbol)
    {
        const bool allowed = std::isalnum(static_cast<unsigned char>(character)) != 0 ||
                             character == '.' || character == '-' || character == '^' ||
                             character == '=';
        if (!allowed) return false;
    }
    return true;
}

/// The trading engine writes local time as "YYYY-MM-DD HH:MM:SS".
bool isValidTimestamp(const std::string& text)
{
    if (text.size() != 19) return false;
    if (text[4] != '-' || text[7] != '-' || text[10] != ' ' || text[13] != ':' ||
        text[16] != ':')
    {
        return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (i == 4 || i == 7 || i == 10 || i == 13 || i == 16) continue;
        if (std::isdigit(static_cast<unsigned char>(text[i])) == 0) return false;
    }
    return true;
}

/// Read a whole file line by line. Returns false when it cannot be opened.
bool readLines(const fs::path& path, std::vector<std::string>& lines,
               std::string& errorMessage)
{
    std::ifstream input(path, std::ios::in);
    if (!input.is_open())
    {
        errorMessage = "cannot open '" + path.string() + "'";
        return false;
    }

    std::string line;
    while (std::getline(input, line))
    {
        lines.push_back(trim(line));
    }
    if (input.bad())
    {
        errorMessage = "error while reading '" + path.string() + "'";
        return false;
    }
    return true;
}

bool headerMatches(const std::vector<std::string>& actual,
                   const std::vector<std::string>& expected)
{
    return actual == expected;
}

bool parseAccountFile(const fs::path& path, AccountState& state,
                      std::string& errorMessage)
{
    std::vector<std::string> lines;
    if (!readLines(path, lines, errorMessage)) return false;
    if (lines.empty())
    {
        errorMessage = "'" + path.filename().string() + "' is empty";
        return false;
    }
    if (!headerMatches(splitCsvLine(lines[0]), {"field", "value"}))
    {
        errorMessage = "bad header in '" + path.filename().string() +
                       "' (expected field,value)";
        return false;
    }

    bool haveCash = false;
    bool haveRealized = false;
    bool haveNextId = false;

    for (std::size_t i = 1; i < lines.size(); ++i)
    {
        if (lines[i].empty()) continue;
        const std::vector<std::string> fields = splitCsvLine(lines[i]);
        if (fields.size() != 2)
        {
            errorMessage = "malformed record on line " + std::to_string(i + 1) +
                           " of '" + path.filename().string() + "'";
            return false;
        }

        const std::string& key = fields[0];
        const std::string& value = fields[1];

        if (key == "cash")
        {
            if (haveCash || !parseDouble(value, state.cash))
            {
                errorMessage = "invalid or duplicate cash value in '" +
                               path.filename().string() + "'";
                return false;
            }
            haveCash = true;
        }
        else if (key == "realized_pnl")
        {
            if (haveRealized || !parseDouble(value, state.realizedPnL))
            {
                errorMessage = "invalid or duplicate realized_pnl value in '" +
                               path.filename().string() + "'";
                return false;
            }
            haveRealized = true;
        }
        else if (key == "next_trade_id")
        {
            if (haveNextId || !parseLongLong(value, state.nextTradeId))
            {
                errorMessage = "invalid or duplicate next_trade_id value in '" +
                               path.filename().string() + "'";
                return false;
            }
            haveNextId = true;
        }
        else
        {
            errorMessage = "unknown field '" + key + "' in '" +
                           path.filename().string() + "'";
            return false;
        }
    }

    if (!haveCash || !haveRealized || !haveNextId)
    {
        errorMessage = "'" + path.filename().string() +
                       "' is missing one of cash, realized_pnl, next_trade_id";
        return false;
    }
    return true;
}

bool parseHoldingsFile(const fs::path& path, AccountState& state,
                       std::string& errorMessage)
{
    std::vector<std::string> lines;
    if (!readLines(path, lines, errorMessage)) return false;
    if (lines.empty())
    {
        errorMessage = "'" + path.filename().string() + "' is empty";
        return false;
    }
    if (!headerMatches(splitCsvLine(lines[0]),
                       {"symbol", "quantity", "average_cost", "total_cost"}))
    {
        errorMessage = "bad header in '" + path.filename().string() +
                       "' (expected symbol,quantity,average_cost,total_cost)";
        return false;
    }

    for (std::size_t i = 1; i < lines.size(); ++i)
    {
        if (lines[i].empty()) continue;
        const std::vector<std::string> fields = splitCsvLine(lines[i]);
        if (fields.size() != 4)
        {
            errorMessage = "malformed holding on line " + std::to_string(i + 1) +
                           " of '" + path.filename().string() + "'";
            return false;
        }

        Holding holding;
        holding.symbol = fields[0];
        if (!parseInt(fields[1], holding.quantity) ||
            !parseDouble(fields[2], holding.avgCost) ||
            !parseDouble(fields[3], holding.totalCost))
        {
            errorMessage = "invalid number in holding on line " +
                           std::to_string(i + 1) + " of '" +
                           path.filename().string() + "'";
            return false;
        }
        state.holdings.push_back(holding);
    }
    return true;
}

bool parseTradesFile(const fs::path& path, AccountState& state,
                     std::string& errorMessage)
{
    std::vector<std::string> lines;
    if (!readLines(path, lines, errorMessage)) return false;
    if (lines.empty())
    {
        errorMessage = "'" + path.filename().string() + "' is empty";
        return false;
    }
    if (!headerMatches(splitCsvLine(lines[0]),
                       {"id", "timestamp", "symbol", "side", "quantity", "price", "total"}))
    {
        errorMessage = "bad header in '" + path.filename().string() +
                       "' (expected id,timestamp,symbol,side,quantity,price,total)";
        return false;
    }

    for (std::size_t i = 1; i < lines.size(); ++i)
    {
        if (lines[i].empty()) continue;
        const std::vector<std::string> fields = splitCsvLine(lines[i]);
        if (fields.size() != 7)
        {
            errorMessage = "malformed transaction on line " + std::to_string(i + 1) +
                           " of '" + path.filename().string() + "'";
            return false;
        }

        Trade trade;
        trade.dateTime = fields[1];
        trade.symbol = fields[2];

        const std::string side = toUpper(fields[3]);
        if (side == "BUY")
        {
            trade.side = TradeSide::Buy;
        }
        else if (side == "SELL")
        {
            trade.side = TradeSide::Sell;
        }
        else
        {
            errorMessage = "invalid side'" + fields[3] + "' on line " +
                           std::to_string(i + 1) + " of '" +
                           path.filename().string() + "'";
            return false;
        }

        if (!parseLongLong(fields[0], trade.id) ||
            !parseInt(fields[4], trade.quantity) ||
            !parseDouble(fields[5], trade.price) ||
            !parseDouble(fields[6], trade.total))
        {
            errorMessage = "invalid number in transaction on line " +
                           std::to_string(i + 1) + " of '" +
                           path.filename().string() + "'";
            return false;
        }
        state.trades.push_back(trade);
    }
    return true;
}

/// Check the snapshot's fields and replay the transactions to prove that cash,
/// realised P/L and holdings all agree with the saved history.
bool validateState(const AccountState& state,
                   const std::function<bool(const std::string&)>& isTradableSymbol,
                   std::string& errorMessage)
{
    if (!std::isfinite(state.cash) || state.cash < 0.0)
    {
        errorMessage = "account.csv: cash must be a non-negative number";
        return false;
    }
    if (!std::isfinite(state.realizedPnL))
    {
        errorMessage = "account.csv: realized_pnl must be a finite number";
        return false;
    }
    if (state.nextTradeId < 1)
    {
        errorMessage = "account.csv: next_trade_id must be at least 1";
        return false;
    }

    std::set<std::string> seenSymbols;
    for (const Holding& holding : state.holdings)
    {
        if (!isValidTickerFormat(holding.symbol))
        {
            errorMessage = "holdings.csv: invalid ticker '" + holding.symbol + "'";
            return false;
        }
        if (isTradableSymbol && !isTradableSymbol(holding.symbol))
        {
            errorMessage = "holdings.csv: unknown or non-tradable ticker '" +
                           holding.symbol + "'";
            return false;
        }
        if (!seenSymbols.insert(holding.symbol).second)
        {
            errorMessage = "holdings.csv: duplicate ticker '" + holding.symbol + "'";
            return false;
        }
        if (holding.quantity <= 0)
        {
            errorMessage = "holdings.csv: '" + holding.symbol +
                           "' has a non-positive quantity";
            return false;
        }
        if (!std::isfinite(holding.avgCost) || holding.avgCost <= 0.0 ||
            !std::isfinite(holding.totalCost) || holding.totalCost < 0.0)
        {
            errorMessage = "holdings.csv: '" + holding.symbol +
                           "' has an invalid average cost or cost basis";
            return false;
        }
        if (!nearlyEqual(holding.totalCost,
                         static_cast<double>(holding.quantity) * holding.avgCost))
        {
            errorMessage = "holdings.csv: '" + holding.symbol +
                           "' cost basis does not match quantity * average cost";
            return false;
        }
    }

    // Replay every transaction with the same weighted-average rules as
    // TradingService. A valid file therefore has to describe a reachable
    // account: cash, realised P/L and positions cannot be edited independently.
    std::map<std::string, Holding> replayed;
    double cash = kStartingCash;
    double realized = 0.0;
    long long previousId = 0;

    for (const Trade& trade : state.trades)
    {
        if (!isValidTickerFormat(trade.symbol))
        {
            errorMessage = "trades.csv: invalid ticker '" + trade.symbol + "'";
            return false;
        }
        if (isTradableSymbol && !isTradableSymbol(trade.symbol))
        {
            errorMessage = "trades.csv: unknown or non-tradable ticker '" +
                           trade.symbol + "'";
            return false;
        }
        if (trade.id <= previousId)
        {
            errorMessage = "trades.csv: transaction ids must be unique and increasing";
            return false;
        }
        if (!isValidTimestamp(trade.dateTime))
        {
            errorMessage = "trades.csv: invalid timestamp '" + trade.dateTime + "'";
            return false;
        }
        if (trade.quantity <= 0)
        {
            errorMessage = "trades.csv: transaction " + std::to_string(trade.id) +
                           " has a non-positive quantity";
            return false;
        }
        if (!std::isfinite(trade.price) || trade.price <= 0.0 ||
            !std::isfinite(trade.total) || trade.total < 0.0)
        {
            errorMessage = "trades.csv: transaction " + std::to_string(trade.id) +
                           " has an invalid price or total";
            return false;
        }
        if (!nearlyEqual(trade.total, static_cast<double>(trade.quantity) * trade.price))
        {
            errorMessage = "trades.csv: transaction " + std::to_string(trade.id) +
                           " total does not match quantity * price";
            return false;
        }

        if (trade.side == TradeSide::Buy)
        {
            cash = roundCents(cash - trade.total);

            Holding& holding = replayed[trade.symbol];
            holding.symbol = trade.symbol;
            const double oldQuantity = static_cast<double>(holding.quantity);
            const double oldAverage = holding.avgCost;
            holding.quantity += trade.quantity;
            holding.avgCost = roundCents(
                (oldQuantity * oldAverage + static_cast<double>(trade.quantity) * trade.price) /
                static_cast<double>(holding.quantity));
            holding.totalCost =
                roundCents(static_cast<double>(holding.quantity) * holding.avgCost);
        }
        else
        {
            const auto found = replayed.find(trade.symbol);
            if (found == replayed.end() || found->second.quantity < trade.quantity)
            {
                errorMessage = "trades.csv: transaction " + std::to_string(trade.id) +
                               " sells more units than are held";
                return false;
            }

            const double costBasis =
                roundCents(static_cast<double>(trade.quantity) * found->second.avgCost);
            realized = roundCents(realized + trade.total - costBasis);
            cash = roundCents(cash + trade.total);

            found->second.quantity -= trade.quantity;
            found->second.totalCost =
                roundCents(static_cast<double>(found->second.quantity) * found->second.avgCost);
            if (found->second.quantity <= 0) replayed.erase(found);
        }

        previousId = trade.id;
    }

    if (state.nextTradeId <= previousId)
    {
        errorMessage = "account.csv: next_trade_id would reuse transaction " +
                       std::to_string(previousId);
        return false;
    }
    if (!nearlyEqual(cash, state.cash))
    {
        errorMessage = "account.csv: cash does not match the transaction history";
        return false;
    }
    if (!nearlyEqual(realized, state.realizedPnL))
    {
        errorMessage = "account.csv: realized_pnl does not match the transaction history";
        return false;
    }
    if (replayed.size() != state.holdings.size())
    {
        errorMessage = "holdings.csv does not match the transaction history";
        return false;
    }
    for (const Holding& declared : state.holdings)
    {
        const auto found = replayed.find(declared.symbol);
        if (found == replayed.end() || found->second.quantity != declared.quantity ||
            !nearlyEqual(found->second.avgCost, declared.avgCost) ||
            !nearlyEqual(found->second.totalCost, declared.totalCost))
        {
            errorMessage = "holdings.csv: position in '" + declared.symbol +
                           "' does not match the transaction history";
            return false;
        }
    }

    return true;
}

/// Best-effort removal of leftover temporary files after a failed save.
void removeTemporaryFiles(const std::vector<fs::path>& paths)
{
    for (const fs::path& path : paths)
    {
        std::error_code ignored;
        fs::remove(path, ignored);
    }
}

} // namespace

const char* AccountRepository::accountFileName()
{
    return "account.csv";
}

const char* AccountRepository::holdingsFileName()
{
    return "holdings.csv";
}

const char* AccountRepository::tradesFileName()
{
    return "trades.csv";
}

bool AccountRepository::save(const AccountState& state, const std::string& directory,
                             std::string& errorMessage)
{
    errorMessage.clear();

    // Never write an account that does not pass its own integrity checks.
    if (!validateState(state, nullptr, errorMessage))
    {
        errorMessage = "refusing to save an invalid account: " + errorMessage;
        return false;
    }

    const fs::path targetDirectory(directory);
    std::error_code createError;
    fs::create_directories(targetDirectory, createError);
    if (createError)
    {
        errorMessage = "cannot create '" + targetDirectory.string() + "': " +
                       createError.message();
        return false;
    }

    std::ostringstream account;
    account << "field,value\n";
    account << "cash," << formatDouble(state.cash) << '\n';
    account << "realized_pnl," << formatDouble(state.realizedPnL) << '\n';
    account << "next_trade_id," << state.nextTradeId << '\n';

    std::ostringstream holdings;
    holdings << "symbol,quantity,average_cost,total_cost\n";
    for (const Holding& holding : state.holdings)
    {
        holdings << holding.symbol << ',' << holding.quantity << ','
                 << formatDouble(holding.avgCost) << ','
                 << formatDouble(holding.totalCost) << '\n';
    }

    std::ostringstream trades;
    trades << "id,timestamp,symbol,side,quantity,price,total\n";
    for (const Trade& trade : state.trades)
    {
        trades << trade.id << ',' << trade.dateTime << ',' << trade.symbol << ','
               << toString(trade.side) << ',' << trade.quantity << ','
               << formatDouble(trade.price) << ',' << formatDouble(trade.total) << '\n';
    }

    struct PendingFile
    {
        fs::path temporary;
        fs::path finalPath;
        std::string contents;
    };

    std::vector<PendingFile> pending;
    pending.push_back({targetDirectory / (std::string(accountFileName()) + ".tmp"),
                       targetDirectory / accountFileName(), account.str()});
    pending.push_back({targetDirectory / (std::string(holdingsFileName()) + ".tmp"),
                       targetDirectory / holdingsFileName(), holdings.str()});
    pending.push_back({targetDirectory / (std::string(tradesFileName()) + ".tmp"),
                       targetDirectory / tradesFileName(), trades.str()});

    std::vector<fs::path> temporaryPaths;
    for (const PendingFile& file : pending) temporaryPaths.push_back(file.temporary);

    // Phase 1: write every temporary file. The real files are still untouched.
    for (const PendingFile& file : pending)
    {
        std::error_code removeError;
        fs::remove(file.temporary, removeError);
        if (fs::exists(file.temporary))
        {
            removeTemporaryFiles(temporaryPaths);
            errorMessage = "cannot replace '" + file.temporary.string() + "': " +
                           removeError.message();
            return false;
        }

        std::ofstream output(file.temporary,
                             std::ios::out | std::ios::trunc | std::ios::binary);
        if (!output.is_open())
        {
            removeTemporaryFiles(temporaryPaths);
            errorMessage = "cannot create '" + file.temporary.string() + "'";
            return false;
        }

        output << file.contents;
        output.close();
        if (output.fail())
        {
            removeTemporaryFiles(temporaryPaths);
            errorMessage = "cannot write '" + file.temporary.string() + "'";
            return false;
        }
    }

    // Phase 2: only now replace the real files.
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        std::error_code renameError;
        fs::rename(pending[i].temporary, pending[i].finalPath, renameError);
        if (renameError)
        {
            removeTemporaryFiles(temporaryPaths);
            errorMessage = "cannot replace '" + pending[i].finalPath.string() + "': " +
                           renameError.message();
            return false;
        }
    }

    return true;
}

AccountLoadResult AccountRepository::load(
    const std::string& directory, AccountState& state, std::string& errorMessage,
    const std::function<bool(const std::string&)>& isTradableSymbol)
{
    errorMessage.clear();

    const fs::path sourceDirectory(directory);
    const fs::path accountPath = sourceDirectory / accountFileName();
    const fs::path holdingsPath = sourceDirectory / holdingsFileName();
    const fs::path tradesPath = sourceDirectory / tradesFileName();

    const auto exists = [](const fs::path& path)
    {
        std::error_code ignored;
        return fs::exists(path, ignored);
    };

    const bool hasAccount = exists(accountPath);
    const bool hasHoldings = exists(holdingsPath);
    const bool hasTrades = exists(tradesPath);

    if (!hasAccount && !hasHoldings && !hasTrades)
    {
        // First-time user: nothing was saved yet.
        return AccountLoadResult::NoAccount;
    }
    if (!hasAccount || !hasHoldings || !hasTrades)
    {
        errorMessage = "saved account is incomplete in '" + sourceDirectory.string() +
                       "' (account.csv, holdings.csv and trades.csv must all exist)";
        return AccountLoadResult::Failed;
    }

    // Parse into a local snapshot first; the caller's snapshot is only replaced
    // once the whole account has been validated.
    AccountState loaded;
    if (!parseAccountFile(accountPath, loaded, errorMessage)) return AccountLoadResult::Failed;
    if (!parseHoldingsFile(holdingsPath, loaded, errorMessage)) return AccountLoadResult::Failed;
    if (!parseTradesFile(tradesPath, loaded, errorMessage)) return AccountLoadResult::Failed;
    if (!validateState(loaded, isTradableSymbol, errorMessage)) return AccountLoadResult::Failed;

    state = std::move(loaded);
    return AccountLoadResult::Loaded;
}

} // namespace marketlab
