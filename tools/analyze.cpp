#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

struct Options {
    std::filesystem::path input = "results/runs.csv";
    std::filesystem::path output = "results/summary.csv";
};

struct SeriesSummary {
    std::size_t minimum = std::numeric_limits<std::size_t>::max();
    std::size_t maximum = 0;
    double max_cpu_seconds = 0.0;
};

Options ParseOptions(int argc, char* argv[])
{
    Options options;
    bool input_seen = false;
    bool output_seen = false;
    for (int index = 1; index < argc; ++index) {
        const std::string option(argv[index]);
        if (option != "--input" && option != "--output") {
            throw std::invalid_argument("Unknown option: " + option);
        }
        if (index + 1 >= argc || std::string_view(argv[index + 1]).empty()
            || std::string_view(argv[index + 1]).substr(0, 2) == "--") {
            throw std::invalid_argument("Missing path for " + option);
        }
        if (option == "--input") {
            if (input_seen) throw std::invalid_argument("Duplicate --input");
            input_seen = true;
            options.input = argv[++index];
        } else {
            if (output_seen) throw std::invalid_argument("Duplicate --output");
            output_seen = true;
            options.output = argv[++index];
        }
    }
    return options;
}

std::uint64_t Unsigned(const std::string& text)
{
    std::uint64_t value = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) {
        throw std::invalid_argument("Invalid unsigned integer: " + text);
    }
    return value;
}

double NonnegativeDouble(const std::string& text)
{
    std::istringstream input(text);
    input.imbue(std::locale::classic());
    input >> std::noskipws;
    double value = 0.0;
    if (!(input >> value) || input.peek() != std::char_traits<char>::eof()
        || !std::isfinite(value) || value < 0.0) {
        throw std::invalid_argument("Invalid nonnegative finite number: " + text);
    }
    return value;
}

std::array<std::string, 6> SplitRow(const std::string& line)
{
    std::array<std::string, 6> fields;
    std::size_t start = 0;
    for (std::size_t index = 0; index < fields.size(); ++index) {
        const auto comma = line.find(',', start);
        if ((index < fields.size() - 1) != (comma != std::string::npos)) {
            throw std::invalid_argument("Expected exactly six CSV columns");
        }
        fields[index] = line.substr(start, comma == std::string::npos ? comma : comma - start);
        if (fields[index].empty()) throw std::invalid_argument("Empty CSV field");
        if (comma != std::string::npos) start = comma + 1;
    }
    return fields;
}

std::array<SeriesSummary, 10> ReadProtocol(const std::filesystem::path& path)
{
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open input protocol: " + path.string());
    std::string line;
    if (!std::getline(input, line)) throw std::invalid_argument("Empty protocol");
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line != "i,run,pmut,seed,cpu_seconds,criterion") {
        throw std::invalid_argument("Invalid CSV header");
    }

    std::array<SeriesSummary, 10> summaries{};
    std::array<std::array<bool, 10>, 10> seen{};
    std::size_t line_number = 1;
    while (std::getline(input, line)) {
        ++line_number;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        try {
            const auto fields = SplitRow(line);
            const auto series = Unsigned(fields[0]);
            const auto run = Unsigned(fields[1]);
            const double pmut = NonnegativeDouble(fields[2]);
            (void)Unsigned(fields[3]); // Validate the saved 64-bit seed without converting it to double.
            const double cpu = NonnegativeDouble(fields[4]);
            const auto criterion = Unsigned(fields[5]);
            if (series > 9 || run < 1 || run > 10 || criterion > 2500) {
                throw std::invalid_argument("Series, run or criterion is out of range");
            }
            const double expected = 0.0004 * std::pow(1.5, static_cast<int>(series));
            if (std::abs(pmut - expected) > expected * 1e-12) {
                throw std::invalid_argument("Pmut does not match the series");
            }
            if (seen[series][run - 1]) throw std::invalid_argument("Duplicate (i,run) pair");
            seen[series][run - 1] = true;
            auto& summary = summaries[series];
            summary.minimum = std::min(summary.minimum, static_cast<std::size_t>(criterion));
            summary.maximum = std::max(summary.maximum, static_cast<std::size_t>(criterion));
            summary.max_cpu_seconds = std::max(summary.max_cpu_seconds, cpu);
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument("Line " + std::to_string(line_number) + ": " + error.what());
        }
    }
    if (!input.eof()) throw std::runtime_error("Error reading input protocol");
    for (std::size_t series = 0; series < seen.size(); ++series) {
        for (std::size_t run = 0; run < seen[series].size(); ++run) {
            if (!seen[series][run]) {
                throw std::invalid_argument("Incomplete protocol: missing series "
                    + std::to_string(series) + ", run " + std::to_string(run + 1));
            }
        }
    }
    return summaries;
}

void WriteSummary(const std::filesystem::path& path,
                  const std::array<SeriesSummary, 10>& summaries)
{
    if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) throw std::runtime_error("Cannot open summary file: " + path.string());
    output.imbue(std::locale::classic());
    output << std::setprecision(std::numeric_limits<double>::max_digits10)
           << "i,stability,quality,max_cpu_seconds\n";
    for (std::size_t series = 0; series < summaries.size(); ++series) {
        const auto& summary = summaries[series];
        output << series << ',' << summary.maximum - summary.minimum << ','
               << summary.minimum << ',' << summary.max_cpu_seconds << '\n';
    }
    output.close();
    if (!output) throw std::runtime_error("Cannot write summary file: " + path.string());
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--help") {
            std::cout << "Usage: analyze [--input results/runs.csv] [--output results/summary.csv]\n";
            return EXIT_SUCCESS;
        }
        const Options options = ParseOptions(argc, argv);
        std::error_code error;
        const bool same_file = std::filesystem::equivalent(options.input, options.output, error);
        if (same_file || std::filesystem::absolute(options.input).lexically_normal()
                         == std::filesystem::absolute(options.output).lexically_normal()) {
            throw std::invalid_argument("Input protocol and output summary must be different files");
        }
        const auto summaries = ReadProtocol(options.input);
        WriteSummary(options.output, summaries);
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "analyze: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
