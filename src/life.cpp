#include "life.hpp"

Solution LifeStep(const Solution& current)
{
    Solution next;
    constexpr int rows = static_cast<int>(kFieldRows);
    constexpr int cols = static_cast<int>(kFieldCols);

    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < cols; ++col) {
            unsigned int neighbors = 0;

            for (int dr = -1; dr <= 1; ++dr) {
                for (int dc = -1; dc <= 1; ++dc) {
                    if (dr == 0 && dc == 0) {
                        continue;
                    }

                    // Signed coordinates keep -1 distinguishable from valid indices.
                    const int neighbor_row = row + dr;
                    const int neighbor_col = col + dc;
                    if (neighbor_row < 0 || neighbor_row >= rows
                        || neighbor_col < 0 || neighbor_col >= cols) {
                        continue;
                    }

                    const auto index = CellIndex(
                        static_cast<std::size_t>(neighbor_row),
                        static_cast<std::size_t>(neighbor_col));
                    if (current.test(index)) {
                        ++neighbors;
                    }
                }
            }

            const auto index = CellIndex(
                static_cast<std::size_t>(row), static_cast<std::size_t>(col));
            const bool alive = current.test(index);
            next.set(index, neighbors == 3 || (alive && neighbors == 2));
        }
    }

    return next;
}
