#include "ga.hpp"
#include "life_fitness.hpp"
#include "output.hpp"
#include "variant17.hpp"

#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace {

struct Options {
    int series;
    int run;
    std::filesystem::path output_dir;
    std::optional<std::uint64_t> seed;
};

std::uint64_t ParseUnsigned(std::string_view value, std::string_view option)
{
    std::uint64_t result = 0;
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    if (value.empty() || parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) {
        throw std::invalid_argument(std::string(option) + " requires an unsigned decimal integer");
    }
    return result;
}

Options ParseOptions(int argc, char* argv[])
{
    std::optional<int> series;
    std::optional<int> run;
    std::optional<std::filesystem::path> output_dir;
    std::optional<std::uint64_t> seed;
    for (int index = 1; index < argc; ++index) {
        const std::string_view option(argv[index]);
        if (option != "--series" && option != "--run"
            && option != "--output-dir" && option != "--seed") {
            throw std::invalid_argument("Unknown option: " + std::string(option));
        }
        if (index + 1 >= argc) {
            throw std::invalid_argument("Missing value for " + std::string(option));
        }
        const std::string_view value(argv[++index]);
        if (option == "--series") {
            if (series) throw std::invalid_argument("Duplicate --series");
            const auto number = ParseUnsigned(value, option);
            if (number > 9) throw std::invalid_argument("--series must belong to 0..9");
            series = static_cast<int>(number);
        } else if (option == "--run") {
            if (run) throw std::invalid_argument("Duplicate --run");
            const auto number = ParseUnsigned(value, option);
            if (number < 1 || number > 10) throw std::invalid_argument("--run must belong to 1..10");
            run = static_cast<int>(number);
        } else if (option == "--output-dir") {
            if (output_dir) throw std::invalid_argument("Duplicate --output-dir");
            if (value.empty() || value.substr(0, 2) == "--") {
                throw std::invalid_argument("--output-dir requires a nonempty directory path");
            }
            output_dir = std::filesystem::path(std::string(value));
        } else {
            if (seed) throw std::invalid_argument("Duplicate --seed");
            seed = ParseUnsigned(value, option);
        }
    }
    if (!series || !run || !output_dir) {
        throw std::invalid_argument("Required options: --series i --run r --output-dir directory");
    }
    return Options{*series, *run, *output_dir, seed};
}

std::uint64_t GenerateSeed()
{
    std::random_device source;
    std::uniform_int_distribution<std::uint64_t> distribution;
    return distribution(source);
}

std::clock_t ReadCpuClock()
{
    const auto ticks = std::clock();
    if (ticks == static_cast<std::clock_t>(-1)) {
        throw std::runtime_error("CPU clock is unavailable");
    }
    return ticks;
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--help") {
            std::cout << "Usage: ga --series i --run r --output-dir directory [--seed s]\n"
                         "  i: 0..9; r: 1..10; s: unsigned 64-bit decimal integer.\n"
                         "  Success: one CSV row i,run,pmut,seed,cpu_seconds,criterion.\n";
            return EXIT_SUCCESS;
        }

        const auto started = ReadCpuClock();
        const Options options = ParseOptions(argc, argv);
        const std::uint64_t seed = options.seed ? *options.seed : GenerateSeed();
        GAConfig config;
        config.mutation_probability = 0.0004 * std::pow(1.5, options.series);
        GeneticAlgorithm algorithm(config, seed,
            std::make_unique<RandomSelection>(), std::make_unique<TwoPointCrossover>(),
            std::make_unique<SwapMutation>(), std::make_unique<LifeFitness>());
        const auto best = algorithm.Run();
        if (!best) {
            throw std::runtime_error("No feasible solution found; no result row was written");
        }
        SaveRunFields(best->solution, options.output_dir, options.series, options.run);
        const auto finished = ReadCpuClock();
        if (finished < started) {
            throw std::runtime_error("CPU clock wrapped during the run");
        }
        const double cpu_seconds = (static_cast<double>(finished) - static_cast<double>(started))
                                   / static_cast<double>(CLOCKS_PER_SEC);

        std::ostringstream row;
        row.imbue(std::locale::classic());
        row << std::setprecision(std::numeric_limits<double>::max_digits10)
            << options.series << ',' << options.run << ',' << config.mutation_probability
            << ',' << seed << ',' << cpu_seconds << ',' << best->evaluation.criterion << '\n';
        std::cout << row.str() << std::flush;
        if (!std::cout) {
            throw std::runtime_error("Cannot write CSV row to stdout");
        }
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "ga: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
