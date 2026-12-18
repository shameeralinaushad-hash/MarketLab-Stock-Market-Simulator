#include "services/MarketDataUpdater.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "util/TextUtils.hpp"

#if defined(_WIN32)
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/wait.h>
#endif

namespace marketlab
{

namespace
{

std::filesystem::path pathFromUtf8(const std::string& text)
{
    return std::filesystem::u8path(text);
}

std::string searchUpward(const std::filesystem::path& start)
{
    std::error_code error;
    if (!std::filesystem::is_directory(start, error))
    {
        return {};
    }

    std::filesystem::path current = start;
    // The script normally lives at <root>/scripts/download_market_data.py.
    // Walking up a few levels covers launching from the project root or from
    // build/bin without hard-coding a depth.
    for (int depth = 0; depth < 6; ++depth)
    {
        if (std::filesystem::is_regular_file(current / "scripts" / "download_market_data.py",
                                             error))
        {
            return current.u8string();
        }
        const std::filesystem::path parent = current.parent_path();
        if (parent.empty() || parent == current)
        {
            break;
        }
        current = parent;
    }
    return {};
}

bool copyFileOverwriting(const std::filesystem::path& source, const std::filesystem::path& target,
                         std::string& errorMessage)
{
    std::error_code error;
    std::filesystem::copy_file(source, target, std::filesystem::copy_options::overwrite_existing,
                               error);
    if (error)
    {
        errorMessage = "Could not write " + target.filename().u8string() + ": " + error.message();
        return false;
    }
    return true;
}

#if defined(_WIN32)
std::wstring widen(const std::string& text)
{
    return pathFromUtf8(text).wstring();
}

/// Try `executable [prefix] --version` without opening a console window.
bool probeInterpreter(const wchar_t* executable, const wchar_t* prefix)
{
    std::wstring commandLine = std::wstring(L"\"") + executable + L"\"";
    if (prefix[0] != L'\0')
    {
        commandLine += L" ";
        commandLine += prefix;
    }
    commandLine += L" --version";

    std::vector<wchar_t> buffer(commandLine.begin(), commandLine.end());
    buffer.push_back(L'\0');

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION info{};
    if (!CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &info))
    {
        return false;
    }

    bool ok = false;
    if (WaitForSingleObject(info.hProcess, 5000) == WAIT_OBJECT_0)
    {
        DWORD exitCode = 1;
        GetExitCodeProcess(info.hProcess, &exitCode);
        ok = exitCode == 0;
    }
    else
    {
        TerminateProcess(info.hProcess, 1);
        WaitForSingleObject(info.hProcess, 1000);
    }

    CloseHandle(info.hThread);
    CloseHandle(info.hProcess);
    return ok;
}
#endif

} // namespace

std::string findProjectRootForMarketDirectory(const std::string& marketDirectory)
{
    if (marketDirectory.empty())
    {
        return {};
    }

    std::error_code error;
    const std::filesystem::path directory =
        std::filesystem::absolute(pathFromUtf8(marketDirectory), error);
    if (error)
    {
        return {};
    }
    return searchUpward(directory);
}

std::string findProjectRoot(const std::string& startDirectory)
{
    if (startDirectory.empty())
    {
        return {};
    }

    std::error_code error;
    const std::filesystem::path directory =
        std::filesystem::absolute(pathFromUtf8(startDirectory), error);
    if (error)
    {
        return {};
    }
    return searchUpward(directory);
}

std::string quoteProcessArgument(const std::string& argument)
{
    // Fast path: nothing that needs quoting.
    if (!argument.empty() && argument.find_first_of(" \t\n\v\"") == std::string::npos)
    {
        return argument;
    }

    // Standard Windows argument quoting: wrap in double quotes and escape any
    // backslashes that sit in front of a quote or the closing quote.
    std::string quoted;
    quoted.push_back('"');
    std::size_t i = 0;
    while (true)
    {
        std::size_t backslashes = 0;
        while (i < argument.size() && argument[i] == '\\')
        {
            ++i;
            ++backslashes;
        }

        if (i == argument.size())
        {
            quoted.append(backslashes * 2, '\\');
            break;
        }

        if (argument[i] == '"')
        {
            quoted.append(backslashes * 2 + 1, '\\');
            quoted.push_back('"');
        }
        else
        {
            quoted.append(backslashes, '\\');
            quoted.push_back(argument[i]);
        }
        ++i;
    }
    quoted.push_back('"');
    return quoted;
}

std::string buildDownloaderArguments(const std::string& scriptPath,
                                     const std::string& outputDirectory)
{
    return quoteProcessArgument(scriptPath) + " --output-dir " +
           quoteProcessArgument(outputDirectory);
}

std::string summarizeUpdateLog(const std::string& logText, int exitCode)
{
    std::vector<std::string> lines;
    std::size_t errorIndex = std::string::npos;
    std::istringstream stream(logText);
    std::string line;
    while (std::getline(stream, line))
    {
        line = trim(line);
        if (line.empty())
        {
            continue;
        }
        if (errorIndex == std::string::npos && line.rfind("ERROR:", 0) == 0)
        {
            errorIndex = lines.size();
        }
        lines.push_back(line);
    }

    std::string summary;
    if (errorIndex != std::string::npos)
    {
        summary = lines[errorIndex];
        // The validation report prints "ERROR: market data validation failed:"
        // followed by one bullet per ticker. Pull the first bullet onto the
        // status line so the user sees why the run was rejected.
        if (!summary.empty() && summary.back() == ':' && errorIndex + 1 < lines.size() &&
            lines[errorIndex + 1].rfind("ERROR:", 0) != 0)
        {
            std::string reason = lines[errorIndex + 1];
            while (!reason.empty() && (reason.front() == '-' || reason.front() == ' '))
            {
                reason.erase(reason.begin());
            }
            if (!reason.empty())
            {
                summary += " " + reason;
            }
        }
    }
    else if (!lines.empty())
    {
        summary = lines.back();
    }
    if (summary.empty())
    {
        summary = "The download script exited with code " + std::to_string(exitCode) + ".";
    }
    if (summary.size() > 180)
    {
        summary = summary.substr(0, 177) + "...";
    }
    return summary;
}

bool prepareMarketUpdateStaging(const std::string& marketDirectory,
                                const std::string& stagingDirectory,
                                std::string& errorMessage)
{
    errorMessage.clear();

    const std::filesystem::path source = pathFromUtf8(marketDirectory) / "instruments.csv";
    std::error_code error;
    if (!std::filesystem::is_regular_file(source, error))
    {
        errorMessage = "instruments.csv was not found in the market data folder.";
        return false;
    }

    const std::filesystem::path staging = pathFromUtf8(stagingDirectory);
    std::filesystem::remove_all(staging, error);
    error.clear();
    std::filesystem::create_directories(staging, error);
    if (error)
    {
        errorMessage = "Could not create the staging folder: " + error.message();
        return false;
    }

    return copyFileOverwriting(source, staging / "instruments.csv", errorMessage);
}

bool publishStagedMarketUpdate(const std::string& stagingDirectory,
                               const std::string& marketDirectory,
                               std::string& errorMessage)
{
    errorMessage.clear();

    const std::filesystem::path staging = pathFromUtf8(stagingDirectory);
    const std::filesystem::path target = pathFromUtf8(marketDirectory);
    const char* const names[2] = {"prices.csv", "manifest.txt"};

    // Make sure both files exist before replacing anything in the live folder.
    std::error_code error;
    for (const char* name : names)
    {
        if (!std::filesystem::is_regular_file(staging / name, error))
        {
            errorMessage = std::string("The download did not produce ") + name + ".";
            return false;
        }
    }

    std::filesystem::create_directories(target, error);
    if (error)
    {
        errorMessage = "Could not create the market data folder: " + error.message();
        return false;
    }

    // Copy both temporary files first, then rename them over the live files.
    // Each rename stays on the same filesystem and is therefore atomic.
    for (const char* name : names)
    {
        if (!copyFileOverwriting(staging / name, target / (std::string(name) + ".tmp"),
                                 errorMessage))
        {
            for (const char* cleanup : names)
            {
                std::error_code ignore;
                std::filesystem::remove(target / (std::string(cleanup) + ".tmp"), ignore);
            }
            return false;
        }
    }

    for (const char* name : names)
    {
        error.clear();
        std::filesystem::rename(target / (std::string(name) + ".tmp"), target / name, error);
        if (error)
        {
            errorMessage = std::string("Could not replace ") + name + ": " + error.message();
            return false;
        }
    }

    return true;
}

MarketDataUpdater::MarketDataUpdater() = default;

MarketDataUpdater::~MarketDataUpdater()
{
    stop();
}

bool MarketDataUpdater::start(const std::string& projectRoot, const std::string& outputDirectory,
                              std::string& errorMessage)
{
    errorMessage.clear();
    if (running_.load())
    {
        errorMessage = "A market data update is already running.";
        return false;
    }

    const std::filesystem::path script =
        pathFromUtf8(projectRoot) / "scripts" / "download_market_data.py";
    std::error_code error;
    if (!std::filesystem::is_regular_file(script, error))
    {
        errorMessage = "scripts/download_market_data.py was not found in the project folder.";
        return false;
    }

    if (worker_.joinable())
    {
        worker_.join();
    }
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        hasResult_ = false;
        result_ = MarketUpdateResult{};
    }

    std::error_code tempError;
    const std::filesystem::path logPath =
        std::filesystem::temp_directory_path(tempError) / "marketlab_market_update.log";

    cancelRequested_.store(false);
    running_.store(true);
    worker_ = std::thread(&MarketDataUpdater::run, this, projectRoot, script.u8string(),
                          outputDirectory, logPath.u8string());
    return true;
}

bool MarketDataUpdater::takeResult(MarketUpdateResult& result)
{
    std::lock_guard<std::mutex> lock(resultMutex_);
    if (!hasResult_)
    {
        return false;
    }
    result = result_;
    result_ = MarketUpdateResult{};
    hasResult_ = false;
    return true;
}

void MarketDataUpdater::stop()
{
    cancelRequested_.store(true);
    {
        std::lock_guard<std::mutex> lock(processMutex_);
#if defined(_WIN32)
        if (processHandle_ != nullptr)
        {
            TerminateProcess(static_cast<HANDLE>(processHandle_), 1);
        }
#endif
    }
    if (worker_.joinable())
    {
        worker_.join();
    }
    running_.store(false);
}

void MarketDataUpdater::run(std::string projectRoot, std::string scriptPath,
                            std::string outputDirectory, std::string logPath)
{
#if defined(_WIN32)
    struct Interpreter
    {
        const wchar_t* executable;
        const wchar_t* prefix;
    };
    const Interpreter candidates[] = {{L"python", L""}, {L"py", L"-3"}, {L"python3", L""}};

    const Interpreter* chosen = nullptr;
    for (const Interpreter& candidate : candidates)
    {
        if (cancelRequested_.load())
        {
            finish({false, "Update cancelled", "The market data download was stopped."});
            return;
        }
        if (probeInterpreter(candidate.executable, candidate.prefix))
        {
            chosen = &candidate;
            break;
        }
    }
    if (chosen == nullptr)
    {
        finish({false, "Python 3 was not found",
                "Install Python 3 and run: python -m pip install yfinance pandas"});
        return;
    }

    std::wstring commandLine = std::wstring(L"\"") + chosen->executable + L"\"";
    if (chosen->prefix[0] != L'\0')
    {
        commandLine += L" ";
        commandLine += chosen->prefix;
    }
    commandLine += L" ";
    commandLine += widen(buildDownloaderArguments(scriptPath, outputDirectory));

    const std::wstring logPathWide = widen(logPath);
    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    HANDLE logHandle = CreateFileW(logPathWide.c_str(), GENERIC_WRITE,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE, &security, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE nulHandle = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   &security, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (logHandle == INVALID_HANDLE_VALUE || nulHandle == INVALID_HANDLE_VALUE)
    {
        if (logHandle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(logHandle);
        }
        if (nulHandle != INVALID_HANDLE_VALUE)
        {
            CloseHandle(nulHandle);
        }
        finish({false, "Could not prepare the update log",
                "The temporary log file could not be created."});
        return;
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    startup.hStdInput = nulHandle;
    startup.hStdOutput = logHandle;
    startup.hStdError = logHandle;

    std::vector<wchar_t> buffer(commandLine.begin(), commandLine.end());
    buffer.push_back(L'\0');
    const std::wstring workingDirectory = widen(projectRoot);

    PROCESS_INFORMATION info{};
    const BOOL created =
        CreateProcessW(nullptr, buffer.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                       workingDirectory.c_str(), &startup, &info);
    const DWORD spawnError = created ? 0 : GetLastError();

    // The child owns its copies of the handles now.
    CloseHandle(logHandle);
    CloseHandle(nulHandle);

    if (!created)
    {
        finish({false, "Could not start Python",
                "Windows error " + std::to_string(spawnError) +
                    " while starting the download script."});
        return;
    }
    CloseHandle(info.hThread);

    {
        std::lock_guard<std::mutex> lock(processMutex_);
        processHandle_ = info.hProcess;
    }

    const auto started = std::chrono::steady_clock::now();
    const auto timeout = std::chrono::seconds(180);
    bool cancelled = false;
    bool timedOut = false;
    int exitCode = -1;

    for (;;)
    {
        if (cancelRequested_.load())
        {
            TerminateProcess(info.hProcess, 1);
            WaitForSingleObject(info.hProcess, 5000);
            cancelled = true;
            break;
        }

        const DWORD waitResult = WaitForSingleObject(info.hProcess, 100);
        if (waitResult == WAIT_OBJECT_0)
        {
            DWORD code = 1;
            GetExitCodeProcess(info.hProcess, &code);
            exitCode = static_cast<int>(code);
            break;
        }
        if (waitResult == WAIT_FAILED)
        {
            break;
        }
        if (std::chrono::steady_clock::now() - started >= timeout)
        {
            TerminateProcess(info.hProcess, 1);
            WaitForSingleObject(info.hProcess, 5000);
            timedOut = true;
            break;
        }
    }

    {
        std::lock_guard<std::mutex> lock(processMutex_);
        processHandle_ = nullptr;
        CloseHandle(info.hProcess);
    }

    if (cancelled)
    {
        finish({false, "Update cancelled", "The market data download was stopped."});
        return;
    }
    if (timedOut)
    {
        finish({false, "Update timed out",
                "The download script did not finish within 180 seconds."});
        return;
    }
#else
    auto shellQuote = [](const std::string& value) {
        std::string quoted = "'";
        for (const char character : value)
        {
            if (character == '\'')
            {
                quoted += "'\\''";
            }
            else
            {
                quoted.push_back(character);
            }
        }
        quoted.push_back('\'');
        return quoted;
    };

    const std::string command = "python3 " + shellQuote(scriptPath) + " --output-dir " +
                                shellQuote(outputDirectory) + " > " + shellQuote(logPath) +
                                " 2>&1";
    const int raw = std::system(command.c_str());
    const int exitCode = raw == -1 ? -1 : (WIFEXITED(raw) ? WEXITSTATUS(raw) : 1);
    if (cancelRequested_.load())
    {
        finish({false, "Update cancelled", "The market data download was stopped."});
        return;
    }
#endif

    std::string logText;
    {
        std::ifstream stream(logPath.c_str(), std::ios::binary);
        std::ostringstream contents;
        if (stream)
        {
            contents << stream.rdbuf();
        }
        logText = contents.str();
    }

    if (exitCode == 0)
    {
        finish({true, "Market data downloaded", "Reloading the updated snapshot."});
    }
    else
    {
        finish({false, "Market data download failed", summarizeUpdateLog(logText, exitCode)});
    }
}

void MarketDataUpdater::finish(MarketUpdateResult result)
{
    {
        std::lock_guard<std::mutex> lock(resultMutex_);
        result_ = std::move(result);
        hasResult_ = true;
    }
    running_.store(false);
}

} // namespace marketlab
