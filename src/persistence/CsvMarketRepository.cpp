#include "persistence/CsvMarketRepository.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "util/TextUtils.hpp"

namespace marketlab
{
namespace
{

constexpr std::size_t maxReportedWarnings = 25;

/// Keep the console readable when a file is badly damaged.
void addWarning(MarketData& data, const std::string& message)
{
    if (data.warnings.size() < maxReportedWarnings)
    {
        data.warnings.push_back(message);
    }
    else if (data.warnings.size() == maxReportedWarnings)
    {
        data.warnings.push_back("further warnings suppressed");
    }
}

/// Split one CSV line into fields. Handles quoted fields containing commas
/// ("JPMorgan Chase & Co." style names) and doubled quotes inside a field.
std::vector<std::string> splitCsvLine(const std::string& line)
{
    std::vector<std::string> fields;
    std::string field;
    bool insideQuotes = false;

    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const char character = line[i];

        if (insideQuotes)
        {
            if (character == '"')
            {
                if (i + 1 < line.size() && line[i + 1] == '"')
                {
                    field += '"'; // Escaped quote.
                    ++i;
                }
                else
                {
                    insideQuotes = false;
                }
            }
            else
            {
                field += character;
            }
        }
        else if (character == '"')
        {
            insideQuotes = true;
        }
        else if (character == ',')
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

/// Read one line and strip the trailing carriage return of CRLF files.
bool readLine(std::ifstream& stream, std::string& line)
{
    if (!std::getline(stream, line))
    {
        return false;
    }
    if (!line.empty() && line.back() == '\r')
    {
        line.pop_back();
    }
    return true;
}

/// Locate a named column so column order in the file does not matter.
bool findColumn(const std::vector<std::string>& header, const std::string& name, std::size_t& index)
{
    const std::string wanted = toUpper(name);
    for (std::size_t i = 0; i < header.size(); ++i)
    {
        if (toUpper(header[i]) == wanted)
        {
            index = i;
            return true;
        }
    }
    return false;
}

bool isLeapYear(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

/// Accept only real calendar dates in the "YYYY-MM-DD" format.
bool parseIsoDate(const std::string& text, int& year, int& month, int& day)
{
    if (text.size() != 10 || text[4] != '-' || text[7] != '-')
    {
        return false;
    }

    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (i == 4 || i == 7)
        {
            continue;
        }
        if (std::isdigit(static_cast<unsigned char>(text[i])) == 0)
        {
            return false;
        }
    }

    year = std::stoi(text.substr(0, 4));
    month = std::stoi(text.substr(5, 2));
    day = std::stoi(text.substr(8, 2));

    if (year < 1900 || year > 2999 || month < 1 || month > 12)
    {
        return false;
    }

    static const int daysPerMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int daysInMonth = daysPerMonth[month - 1];
    if (month == 2 && isLeapYear(year))
    {
        daysInMonth = 29;
    }

    return day >= 1 && day <= daysInMonth;
}

/// Parse a full field as a number; reject trailing garbage, NaN and infinity.
bool parseNumber(const std::string& text, double& value)
{
    if (text.empty())
    {
        return false;
    }

    char* end = nullptr;
    const double parsed = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || end == nullptr || *end != '\0')
    {
        return false;
    }
    if (!std::isfinite(parsed))
    {
        return false;
    }

    value = parsed;
    return true;
}

Instrument* findInstrumentBySymbol(std::vector<Instrument>& instruments, const std::string& symbol)
{
    const std::string wanted = toUpper(symbol);
    for (Instrument& instrument : instruments)
    {
        if (toUpper(instrument.symbol) == wanted)
        {
            return &instrument;
        }
    }
    return nullptr;
}

bool loadInstruments(const std::string& path, MarketData& data, std::string& errorMessage)
{
    std::ifstream file(path);
    if (!file)
    {
        errorMessage = "Could not open " + path + ". Run scripts/download_market_data.py to create it.";
        return false;
    }

    std::string line;
    if (!readLine(file, line))
    {
        errorMessage = path + " is empty.";
        return false;
    }

    // Tolerate a UTF-8 byte order mark written by spreadsheet tools.
    if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF)
    {
        line.erase(0, 3);
    }

    const std::vector<std::string> header = splitCsvLine(line);

    std::size_t symbolColumn = 0;
    std::size_t nameColumn = 0;
    std::size_t sectorColumn = 0;
    std::size_t typeColumn = 0;
    std::size_t tradableColumn = 0;
    const bool headerIsValid =
        findColumn(header, "symbol", symbolColumn) && findColumn(header, "name", nameColumn) &&
        findColumn(header, "sector", sectorColumn) && findColumn(header, "type", typeColumn) &&
        findColumn(header, "tradable", tradableColumn);

    if (!headerIsValid)
    {
        errorMessage = path + " has an unexpected header. Expected: symbol,name,sector,type,tradable";
        return false;
    }

    std::size_t lineNumber = 1;
    while (readLine(file, line))
    {
        ++lineNumber;
        if (trim(line).empty())
        {
            continue;
        }

        const std::vector<std::string> fields = splitCsvLine(line);
        const std::size_t widest = std::max({symbolColumn, nameColumn, sectorColumn, typeColumn, tradableColumn});
        if (fields.size() <= widest)
        {
            ++data.skippedInstrumentRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": too few columns, row skipped");
            continue;
        }

        Instrument instrument;
        instrument.symbol = fields[symbolColumn];
        instrument.name = fields[nameColumn];
        instrument.sector = fields[sectorColumn];

        if (instrument.symbol.empty())
        {
            ++data.skippedInstrumentRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": empty symbol, row skipped");
            continue;
        }

        const std::string type = toUpper(fields[typeColumn]);
        if (type == "STOCK")
        {
            instrument.instrumentType = InstrumentType::Stock;
        }
        else if (type == "COMMODITY")
        {
            instrument.instrumentType = InstrumentType::Commodity;
        }
        else if (type == "INDEX")
        {
            instrument.instrumentType = InstrumentType::Index;
        }
        else
        {
            ++data.skippedInstrumentRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": unknown type '" +
                                  fields[typeColumn] + "', row skipped");
            continue;
        }

        const std::string tradable = toUpper(fields[tradableColumn]);
        if (tradable == "TRUE" || tradable == "1")
        {
            instrument.tradable = true;
        }
        else if (tradable == "FALSE" || tradable == "0")
        {
            instrument.tradable = false;
        }
        else
        {
            ++data.skippedInstrumentRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": unknown tradable value '" +
                                  fields[tradableColumn] + "', row skipped");
            continue;
        }

        if (findInstrumentBySymbol(data.instruments, instrument.symbol) != nullptr)
        {
            ++data.skippedInstrumentRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": duplicate symbol '" +
                                  instrument.symbol + "', row skipped");
            continue;
        }

        data.instruments.push_back(instrument);
    }

    if (data.instruments.empty())
    {
        errorMessage = path + " did not contain any valid instrument rows.";
        return false;
    }

    return true;
}

bool loadPrices(const std::string& path, MarketData& data, std::string& errorMessage)
{
    std::ifstream file(path);
    if (!file)
    {
        errorMessage = "Could not open " + path + ". Run scripts/download_market_data.py to create it.";
        return false;
    }

    std::string line;
    if (!readLine(file, line))
    {
        errorMessage = path + " is empty.";
        return false;
    }

    if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF)
    {
        line.erase(0, 3);
    }

    const std::vector<std::string> header = splitCsvLine(line);

    std::size_t symbolColumn = 0;
    std::size_t dateColumn = 0;
    std::size_t closeColumn = 0;
    const bool headerIsValid = findColumn(header, "symbol", symbolColumn) &&
                               findColumn(header, "date", dateColumn) &&
                               findColumn(header, "close", closeColumn);

    if (!headerIsValid)
    {
        errorMessage = path + " has an unexpected header. Expected: symbol,date,close";
        return false;
    }

    const std::size_t widest = std::max({symbolColumn, dateColumn, closeColumn});
    std::size_t lineNumber = 1;

    while (readLine(file, line))
    {
        ++lineNumber;
        if (trim(line).empty())
        {
            continue;
        }

        const std::vector<std::string> fields = splitCsvLine(line);
        if (fields.size() <= widest)
        {
            ++data.skippedPriceRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": too few columns, row skipped");
            continue;
        }

        Instrument* instrument = findInstrumentBySymbol(data.instruments, fields[symbolColumn]);
        if (instrument == nullptr)
        {
            ++data.skippedPriceRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": unknown symbol '" +
                                  fields[symbolColumn] + "', row skipped");
            continue;
        }

        int year = 0;
        int month = 0;
        int day = 0;
        if (!parseIsoDate(fields[dateColumn], year, month, day))
        {
            ++data.skippedPriceRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": invalid date '" +
                                  fields[dateColumn] + "', row skipped");
            continue;
        }

        double close = 0.0;
        if (!parseNumber(fields[closeColumn], close) || close <= 0.0)
        {
            ++data.skippedPriceRows;
            addWarning(data, path + ":" + std::to_string(lineNumber) + ": invalid close '" +
                                  fields[closeColumn] + "', row skipped");
            continue;
        }

        instrument->history.push_back(PricePoint{fields[dateColumn], close});
    }

    // The file is supposed to be sorted, but the runtime guarantees it anyway
    // so later phases can rely on history.back() being the latest close.
    for (Instrument& instrument : data.instruments)
    {
        std::vector<PricePoint>& history = instrument.history;

        std::sort(history.begin(), history.end(),
                  [](const PricePoint& left, const PricePoint& right) { return left.date < right.date; });

        const auto duplicateStart =
            std::unique(history.begin(), history.end(),
                        [](const PricePoint& left, const PricePoint& right) { return left.date == right.date; });

        if (duplicateStart != history.end())
        {
            const std::size_t removed = static_cast<std::size_t>(history.end() - duplicateStart);
            data.duplicatePriceRows += removed;
            addWarning(data, instrument.symbol + ": " + std::to_string(removed) +
                                  " duplicate date(s) removed, first value kept");
            history.erase(duplicateStart, history.end());
        }

        data.priceRecordCount += history.size();
    }

    return true;
}

} // namespace

bool CsvMarketRepository::load(const std::string& marketDirectory, MarketData& data, std::string& errorMessage)
{
    data = MarketData{};
    errorMessage.clear();

    const std::filesystem::path directory(marketDirectory);
    const std::string instrumentsPath = (directory / "instruments.csv").string();
    const std::string pricesPath = (directory / "prices.csv").string();

    if (!loadInstruments(instrumentsPath, data, errorMessage))
    {
        data = MarketData{};
        return false;
    }

    if (!loadPrices(pricesPath, data, errorMessage))
    {
        data = MarketData{};
        return false;
    }

    if (data.priceRecordCount == 0)
    {
        // Loading "succeeded" but the snapshot is unusable; say so instead of
        // pretending the market has no prices.
        addWarning(data, pricesPath + " contained no usable price rows");
    }

    return true;
}

} // namespace marketlab
