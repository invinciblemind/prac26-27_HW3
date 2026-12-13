#ifndef HW3_SOLUTION_HPP
#define HW3_SOLUTION_HPP

#include <bitset>
#include <cstddef>

inline constexpr std::size_t kFieldRows = 50;
inline constexpr std::size_t kFieldCols = 50;
inline constexpr std::size_t kCellCount = kFieldRows * kFieldCols;

using Solution = std::bitset<kCellCount>;

// Precondition: row < kFieldRows and col < kFieldCols.
// Rows are stored consecutively, starting with cell (0, 0) at bit 0.
constexpr std::size_t CellIndex(std::size_t row, std::size_t col) noexcept
{
    return row * kFieldCols + col;
}

struct Evaluation {
    std::size_t criterion;       // Live cells after 100 Life steps, without penalty.
    bool feasible;               // States after steps 100 and 101 differ.
    std::size_t penalized_value; // Value to minimize, including any penalty.
};

#endif // HW3_SOLUTION_HPP
