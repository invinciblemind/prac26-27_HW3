#ifndef HW3_OUTPUT_HPP
#define HW3_OUTPUT_HPP

#include "solution.hpp"

#include <filesystem>

// Saves the initial field and its state after 100 steps as UTF-8 matrices.
// series and run must be validated by the caller; existing files are replaced.
// Directory creation and file write failures throw std::runtime_error.
void SaveRunFields(const Solution& initial, const std::filesystem::path& output_dir,
                   int series, int run);

#endif // HW3_OUTPUT_HPP
