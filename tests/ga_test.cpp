#include "fitness.hpp"
#include "life_fitness.hpp"
#include "operations.hpp"
#include "solution.hpp"

#include <cstdlib>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

static_assert(std::is_same_v<Solution, std::bitset<2500>>);
static_assert(CellIndex(0, 0) == 0);
static_assert(CellIndex(0, 49) == 49);
static_assert(CellIndex(1, 0) == 50);
static_assert(CellIndex(49, 49) == 2499);

static_assert(std::is_abstract_v<ISelection>);
static_assert(std::is_abstract_v<ICrossover>);
static_assert(std::is_abstract_v<IMutation>);
static_assert(std::is_abstract_v<IFitness>);
static_assert(std::has_virtual_destructor_v<ISelection>);
static_assert(std::has_virtual_destructor_v<ICrossover>);
static_assert(std::has_virtual_destructor_v<IMutation>);
static_assert(std::has_virtual_destructor_v<IFitness>);
static_assert(std::is_base_of_v<IFitness, LifeFitness>);
static_assert(!std::is_abstract_v<LifeFitness>);

namespace {

void TestSolutionCopies()
{
    Solution saved;
    {
        Solution parent;
        parent.set(CellIndex(0, 0));
        parent.set(CellIndex(49, 49));
        saved = parent;

        Solution offspring = parent;
        offspring.reset(CellIndex(0, 0));
        offspring.set(CellIndex(1, 0));

        if (parent.count() != 2 || !parent.test(CellIndex(0, 0))
            || parent.test(CellIndex(1, 0)) || parent != saved
            || offspring == parent) {
            throw std::runtime_error("Changing an offspring modified its parent or saved copy");
        }
    }

    if (saved.count() != 2 || !saved.test(CellIndex(0, 0))
        || !saved.test(CellIndex(49, 49))) {
        throw std::runtime_error("Saved solution did not survive its parent's lifetime");
    }
}

Solution Pattern(std::initializer_list<std::pair<std::size_t, std::size_t>> cells)
{
    Solution field;
    for (const auto& cell : cells) {
        if (cell.first >= kFieldRows || cell.second >= kFieldCols) {
            throw std::runtime_error("Invalid test pattern coordinates");
        }
        field.set(CellIndex(cell.first, cell.second));
    }
    return field;
}

void ExpectEvaluation(const IFitness& fitness, const Solution& solution,
                      const Evaluation& expected, const std::string& context)
{
    const Solution before = solution;
    const Evaluation actual = fitness.Evaluate(solution);
    if (solution != before) {
        throw std::runtime_error(context + ": evaluation changed the initial field");
    }
    if (actual.criterion != expected.criterion || actual.feasible != expected.feasible
        || actual.penalized_value != expected.penalized_value) {
        throw std::runtime_error(context + ": expected (criterion="
            + std::to_string(expected.criterion) + ", feasible="
            + std::to_string(expected.feasible) + ", penalized="
            + std::to_string(expected.penalized_value) + "), got (criterion="
            + std::to_string(actual.criterion) + ", feasible="
            + std::to_string(actual.feasible) + ", penalized="
            + std::to_string(actual.penalized_value) + ")");
    }
}

void TestLifeFitness()
{
    // Exercise the same polymorphic ownership that GeneticAlgorithm will use.
    const std::unique_ptr<IFitness> fitness = std::make_unique<LifeFitness>();
    ExpectEvaluation(*fitness, Solution{}, {0, false, 2501}, "Empty field");
    ExpectEvaluation(*fitness, Pattern({{25, 25}}), {0, false, 2501}, "Extinct field");
    ExpectEvaluation(*fitness, Pattern({{20, 20}, {20, 21}, {21, 20}, {21, 21}}),
                     {4, false, 2505}, "Stationary block");

    const Solution blinker = Pattern({{25, 24}, {25, 25}, {25, 26}});
    // Equal live-cell counts at steps 100 and 101 do not imply equal states.
    ExpectEvaluation(*fitness, blinker, {3, true, 3}, "Period-two oscillator");
    ExpectEvaluation(*fitness, Pattern({{10, 11}, {11, 12}, {12, 10}, {12, 11}, {12, 12}}),
                     {5, true, 5}, "Moving glider");

    // Initially moving, but becomes a stationary four-cell block near the corner.
    ExpectEvaluation(*fitness, Pattern({{47, 48}, {48, 49}, {49, 47}, {49, 48}, {49, 49}}),
                     {4, false, 2505}, "Glider stabilized at boundary");

    // R-pentomino on this finite field: 72, 78, 81 cells at steps 99, 100, 101.
    // The expected count was checked independently by counting neighbors in a set of cells.
    ExpectEvaluation(*fitness, Pattern({{24, 25}, {24, 26}, {25, 24}, {25, 25}, {26, 25}}),
                     {78, true, 78}, "Criterion is counted at exactly step 100");

    ExpectEvaluation(*fitness, Pattern({{5, 5}, {5, 6}, {6, 5}, {6, 6},
                                       {25, 24}, {25, 25}, {25, 26}}),
                     {7, true, 7}, "Stationary block with a separate oscillator");
    ExpectEvaluation(*fitness, blinker, {3, true, 3}, "Repeated evaluation");
}

} // namespace

int main()
{
    try {
        TestSolutionCopies();
        TestLifeFitness();
        std::cout << "PASS: solution representation, copy independence, interfaces, "
                     "100-step fitness, feasibility, penalty, unchanged input.\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
