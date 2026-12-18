#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace marketlab
{

/// Outcome of one background market-data update started by MarketDataUpdater.
struct MarketUpdateResult
{
    bool success = false;
    std::string headline; ///< Short status line, e.g. "Market data updated".
    std::string detail;   ///< Extra information, or the failure reason.
};

/// Project root inferred from a market directory (walking upward until
/// scripts/download_market_data.py is found). Empty when the script is missing.
std::string findProjectRootForMarketDirectory(const std::string& marketDirectory);

/// Walk upward from `startDirectory` looking for scripts/download_market_data.py.
/// Returns the project root, or an empty string when the script is not found.
std::string findProjectRoot(const std::string& startDirectory);

/// Quote one argument for a Windows command line so paths with spaces survive.
/// Exposed so the headless tests can verify the escaping.
std::string quoteProcessArgument(const std::string& argument);

/// Arguments passed to the Python script (without the interpreter):
/// `<script> --output-dir <directory>`, quoted when needed.
std::string buildDownloaderArguments(const std::string& scriptPath,
                                     const std::string& outputDirectory);

/// Reduce the downloader's captured stdout/stderr to one concise failure line.
/// Prefers an "ERROR:" line, otherwise the last non-empty line, otherwise the
/// exit code.
std::string summarizeUpdateLog(const std::string& logText, int exitCode);

/// Copy instruments.csv into the staging directory before the downloader runs.
/// The script writes prices.csv and manifest.txt there, so the live market
/// files stay untouched until the download has succeeded and been validated.
bool prepareMarketUpdateStaging(const std::string& marketDirectory,
                                const std::string& stagingDirectory,
                                std::string& errorMessage);

/// Atomically publish prices.csv and manifest.txt from the staging directory
/// into the live market directory (temp file + rename per file).
bool publishStagedMarketUpdate(const std::string& stagingDirectory,
                               const std::string& marketDirectory,
                               std::string& errorMessage);

/// Runs scripts/download_market_data.py in a background process so the SFML
/// event loop never blocks. The C++ code makes no network calls itself; the
/// Python process downloads only when the user explicitly asks for an update.
class MarketDataUpdater
{
public:
    MarketDataUpdater();
    ~MarketDataUpdater();

    MarketDataUpdater(const MarketDataUpdater&) = delete;
    MarketDataUpdater& operator=(const MarketDataUpdater&) = delete;

    /// Start the downloader script in a background thread. Returns false and
    /// fills `errorMessage` when a run is already active or the script is
    /// missing. `outputDirectory` is the staging folder the script writes to.
    bool start(const std::string& projectRoot, const std::string& outputDirectory,
               std::string& errorMessage);

    bool isRunning() const { return running_.load(); }

    /// Consume the finished result. Returns true once after a run completes.
    bool takeResult(MarketUpdateResult& result);

    /// Stop a running download and wait for the worker thread to finish. The
    /// script only writes to the staging directory, so cancelling never touches
    /// the live market files.
    void stop();

private:
    void run(std::string projectRoot, std::string scriptPath, std::string outputDirectory,
             std::string logPath);
    void finish(MarketUpdateResult result);

    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> cancelRequested_{false};

    std::mutex resultMutex_;
    MarketUpdateResult result_;
    bool hasResult_ = false;

    std::mutex processMutex_;
    void* processHandle_ = nullptr; ///< Win32 process handle while a run is active.
};

} // namespace marketlab
