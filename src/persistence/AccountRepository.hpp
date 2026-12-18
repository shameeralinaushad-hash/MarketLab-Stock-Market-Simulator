#pragma once

#include <functional>
#include <string>

#include "domain/AccountState.hpp"

namespace marketlab
{

/// Result of asking the repository for the saved account.
enum class AccountLoadResult
{
    Loaded,    ///< A complete, valid account was read into the snapshot.
    NoAccount, ///< No saved files yet: a first-time user.
    Failed     ///< Files exist but are missing, corrupt or inconsistent.
};

/// File-based storage for one paper-trading account.
///
/// Three small, human-readable CSV files live side by side in the user
/// directory (`data/user/` in production):
///
///   account.csv    key/value pairs: cash, realized_pnl, next_trade_id
///   holdings.csv   symbol,quantity,average_cost,total_cost
///   trades.csv     id,timestamp,symbol,side,quantity,price,total
///
/// The repository only converts between those files and an `AccountState`.
/// It never invents values, never executes trades, and on any error it reports
/// the problem instead of guessing. A failed load leaves the caller's snapshot
/// untouched; a failed save leaves the previous files untouched.
class AccountRepository
{
public:
    /// Write the snapshot to `directory`, creating the directory if needed.
    ///
    /// Each file is first written to `<name>.tmp` and only renamed over the real
    /// file after all three temporary files were written successfully, so a
    /// failed save never truncates the last good account. Returns false and
    /// fills `errorMessage` on failure.
    static bool save(const AccountState& state, const std::string& directory,
                     std::string& errorMessage);

    /// Read the saved account from `directory`.
    ///
    /// `isTradableSymbol` is supplied by the caller (which owns the market
    /// snapshot) so unknown tickers and display-only indices are rejected.
    /// The output snapshot is only replaced when the whole account is valid.
    static AccountLoadResult load(const std::string& directory, AccountState& state,
                                  std::string& errorMessage,
                                  const std::function<bool(const std::string&)>& isTradableSymbol);

    // File names, exposed so the application and tests can report them.
    static const char* accountFileName();
    static const char* holdingsFileName();
    static const char* tradesFileName();
};

} // namespace marketlab
