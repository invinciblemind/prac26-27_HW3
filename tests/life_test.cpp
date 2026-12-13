#include "life.hpp"

#include <array>
#include <cstdlib>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

using Cell = std::pair<std::size_t, std::size_t>;

Solution Pattern(std::initializer_list<Cell> cells,
                 std::size_t row_offset = 0, std::size_t col_offset = 0)
{
    Solution field;
    for (const auto& cell : cells) {
        const auto row = cell.first + row_offset;
        const auto col = cell.second + col_offset;
        if (row >= kFieldRows || col >= kFieldCols) {
            throw std::runtime_error("Invalid test pattern coordinates");
        }
        field.set(CellIndex(row, col));
    }
    return field;
}

void ExpectEqual(const Solution& actual, const Solution& expected,
                 const std::string& context)
{
    if (actual != expected) {
        for (std::size_t row = 0; row < kFieldRows; ++row) {
            for (std::size_t col = 0; col < kFieldCols; ++col) {
                const auto index = CellIndex(row, col);
                if (actual.test(index) != expected.test(index)) {
                    throw std::runtime_error(context + ": mismatch at ("
                        + std::to_string(row) + ", " + std::to_string(col) + ")");
                }
            }
        }
    }
}

Solution CheckedStep(const Solution& field)
{
    const Solution before = field;
    const Solution next = LifeStep(field);
    ExpectEqual(field, before, "Input must remain unchanged");
    return next;
}

Solution Rotate(const Solution& field)
{
    Solution rotated;
    for (std::size_t row = 0; row < kFieldRows; ++row) {
        for (std::size_t col = 0; col < kFieldCols; ++col) {
            if (field.test(CellIndex(row, col))) {
                rotated.set(CellIndex(col, kFieldRows - 1 - row));
            }
        }
    }
    return rotated;
}

void TestEmptyAndIsolated()
{
    ExpectEqual(CheckedStep(Solution{}), Solution{}, "Empty field");
    ExpectEqual(CheckedStep(Pattern({{25, 25}})), Solution{}, "Isolated cell");
    ExpectEqual(CheckedStep(Pattern({{10, 10}, {10, 11}})), Solution{}, "Isolated pair");
}

void TestAllNeighborhoods()
{
    const std::array<Cell, 8> neighbors{{
        {24, 24}, {24, 25}, {24, 26}, {25, 24},
        {25, 26}, {26, 24}, {26, 25}, {26, 26}
    }};

    // Both center states and all 256 arrangements of its eight neighbors.
    for (unsigned int alive = 0; alive < 2; ++alive) {
        for (unsigned int mask = 0; mask < 256; ++mask) {
            Solution field;
            field.set(CellIndex(25, 25), alive != 0);
            unsigned int count = 0;
            for (std::size_t bit = 0; bit < neighbors.size(); ++bit) {
                if ((mask & (1U << bit)) != 0) {
                    field.set(CellIndex(neighbors[bit].first, neighbors[bit].second));
                    ++count;
                }
            }

            // Explicit rule table, independent of the engine's condition.
            const std::array<bool, 9> dead_rule{{
                false, false, false, true, false, false, false, false, false
            }};
            const std::array<bool, 9> live_rule{{
                false, false, true, true, false, false, false, false, false
            }};
            const bool expected = alive != 0 ? live_rule[count] : dead_rule[count];
            if (CheckedStep(field).test(CellIndex(25, 25)) != expected) {
                throw std::runtime_error("Local rule failed: alive="
                    + std::to_string(alive) + ", mask=" + std::to_string(mask));
            }
        }
    }
}

void TestBlocks()
{
    const Solution interior = Pattern({{20, 20}, {20, 21}, {21, 20}, {21, 21}});
    ExpectEqual(CheckedStep(interior), interior, "Interior block");

    Solution edge = Pattern({{0, 20}, {0, 21}, {1, 20}, {1, 21}});
    Solution corner = Pattern({{0, 0}, {0, 1}, {1, 0}, {1, 1}});
    for (int rotation = 0; rotation < 4; ++rotation) {
        ExpectEqual(CheckedStep(edge), edge, "Edge block");
        ExpectEqual(CheckedStep(corner), corner, "Corner block");
        edge = Rotate(edge);
        corner = Rotate(corner);
    }
}

void TestBlinker()
{
    const Solution horizontal = Pattern({{25, 24}, {25, 25}, {25, 26}});
    const Solution vertical = Pattern({{24, 25}, {25, 25}, {26, 25}});
    ExpectEqual(CheckedStep(horizontal), vertical, "Blinker first phase");
    ExpectEqual(CheckedStep(vertical), horizontal, "Blinker second phase");

    Solution field = horizontal;
    for (int step = 0; step < 100; ++step) {
        field = CheckedStep(field);
    }
    ExpectEqual(field, horizontal, "Blinker after 100 steps");
}

void TestGlider()
{
    const Solution initial = Pattern({{0, 1}, {1, 2}, {2, 0}, {2, 1}, {2, 2}}, 10, 10);
    const std::array<Solution, 4> phases{{
        Pattern({{1, 0}, {1, 2}, {2, 1}, {2, 2}, {3, 1}}, 10, 10),
        Pattern({{1, 2}, {2, 0}, {2, 2}, {3, 1}, {3, 2}}, 10, 10),
        Pattern({{1, 1}, {2, 2}, {2, 3}, {3, 1}, {3, 2}}, 10, 10),
        Pattern({{1, 2}, {2, 3}, {3, 1}, {3, 2}, {3, 3}}, 10, 10)
    }};

    Solution field = initial;
    for (std::size_t step = 0; step < phases.size(); ++step) {
        field = CheckedStep(field);
        ExpectEqual(field, phases[step], "Glider step " + std::to_string(step + 1));
    }
    for (int step = 4; step < 100; ++step) {
        field = CheckedStep(field);
    }
    const Solution shifted = Pattern({{0, 1}, {1, 2}, {2, 0}, {2, 1}, {2, 2}}, 35, 35);
    ExpectEqual(field, shifted, "Glider after 100 steps: shift by (25, 25)");
}

void CheckBoundarySequence(Solution initial, std::array<Solution, 5> phases)
{
    // Rotate fixtures to exercise every edge or every corner.
    for (int rotation = 0; rotation < 4; ++rotation) {
        Solution field = initial;
        for (std::size_t step = 0; step < phases.size(); ++step) {
            field = CheckedStep(field);
            ExpectEqual(field, phases[step], "Boundary glider, rotation "
                + std::to_string(rotation) + ", step " + std::to_string(step + 1));
        }
        initial = Rotate(initial);
        for (auto& phase : phases) {
            phase = Rotate(phase);
        }
    }
}

void TestBoundaryGliders()
{
    CheckBoundarySequence(
        Pattern({{0, 1}, {1, 2}, {2, 0}, {2, 1}, {2, 2}}, 20, 47),
        {{Pattern({{1, 0}, {1, 2}, {2, 1}, {2, 2}, {3, 1}}, 20, 47),
          Pattern({{1, 2}, {2, 0}, {2, 2}, {3, 1}, {3, 2}}, 20, 47),
          Pattern({{1, 1}, {2, 2}, {3, 1}, {3, 2}}, 20, 47),
          Pattern({{2, 2}, {3, 1}, {3, 2}}, 20, 47),
          Pattern({{2, 1}, {2, 2}, {3, 1}, {3, 2}}, 20, 47)}});

    CheckBoundarySequence(
        Pattern({{0, 1}, {1, 2}, {2, 0}, {2, 1}, {2, 2}}, 47, 47),
        {{Pattern({{1, 0}, {1, 2}, {2, 1}, {2, 2}}, 47, 47),
          Pattern({{1, 2}, {2, 1}, {2, 2}}, 47, 47),
          Pattern({{1, 1}, {1, 2}, {2, 1}, {2, 2}}, 47, 47),
          Pattern({{1, 1}, {1, 2}, {2, 1}, {2, 2}}, 47, 47),
          Pattern({{1, 1}, {1, 2}, {2, 1}, {2, 2}}, 47, 47)}});
}

void TestNoWrapping()
{
    Solution field = Pattern({{0, 0}, {0, 49}, {49, 0}});
    for (int rotation = 0; rotation < 4; ++rotation) {
        ExpectEqual(CheckedStep(field), Solution{}, "Opposite edges must not interact");
        field = Rotate(field);
    }
}

} // namespace

int main()
{
    try {
        TestEmptyAndIsolated();
        TestAllNeighborhoods();
        TestBlocks();
        TestBlinker();
        TestGlider();
        TestBoundaryGliders();
        TestNoWrapping();
        std::cout << "PASS: 512 neighborhoods, empty/isolated fields, blocks, blinker, "
                     "glider, all edges/corners, no wrapping, unchanged input.\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
