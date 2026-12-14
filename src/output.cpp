#include "output.hpp"

#include "life.hpp"

#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

namespace {

void WriteField(const Solution& field, const std::filesystem::path& path)
{
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        throw std::runtime_error("Cannot open field file: " + path.string());
    }
    for (std::size_t row = 0; row < kFieldRows; ++row) {
        for (std::size_t col = 0; col < kFieldCols; ++col) {
            output << (field.test(CellIndex(row, col)) ? u8"Х" : "-");
        }
        output << '\n';
    }
    output.close();
    if (!output) {
        throw std::runtime_error("Cannot write field file: " + path.string());
    }
}

} // namespace

void SaveRunFields(const Solution& initial, const std::filesystem::path& output_dir,
                   int series, int run)
{
    std::error_code error;
    std::filesystem::create_directories(output_dir, error);
    if (error) {
        throw std::runtime_error("Cannot create output directory: "
                                 + output_dir.string() + ": " + error.message());
    }

    Solution after100 = initial;
    for (int step = 0; step < 100; ++step) {
        after100 = LifeStep(after100);
    }
    const std::string prefix = "series_" + std::to_string(series)
                               + "_run_" + std::to_string(run);
    WriteField(initial, output_dir / (prefix + "_sol.txt"));
    WriteField(after100, output_dir / (prefix + "_sol_after100.txt"));
}
