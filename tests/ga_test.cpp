#include "fitness.hpp"
#include "life_fitness.hpp"
#include "operations.hpp"
#include "solution.hpp"
#include "variant17.hpp"

#include <array>
#include <cstdlib>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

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
static_assert(std::is_base_of_v<ISelection, RandomSelection>);
static_assert(std::is_base_of_v<ICrossover, TwoPointCrossover>);
static_assert(std::is_base_of_v<IMutation, SwapMutation>);

namespace {

void Require(bool condition, const std::string& context)
{
    if (!condition) {
        throw std::runtime_error(context);
    }
}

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

void TestRandomSelection()
{
    const std::unique_ptr<ISelection> selection = std::make_unique<RandomSelection>();
    std::vector<Solution> population(4);
    for (std::size_t index = 0; index < population.size(); ++index) {
        population[index].set(index);
    }
    const auto before = population;
    std::mt19937_64 random(1701);
    std::mt19937_64 replay(1701);
    const auto initial_random = random;
    std::array<std::array<unsigned int, 4>, 4> counts{};

    for (int attempt = 0; attempt < 12000; ++attempt) {
        const auto parents = selection->Select(population, random);
        Require(parents == selection->Select(population, replay), "Selection replay differs");
        Require(parents.first < population.size() && parents.second < population.size(),
                "Selected parent index is out of range");
        Require(parents.first != parents.second, "Selected the same parent twice");
        ++counts[parents.first][parents.second];
    }
    Require(population == before, "Selection modified the population");
    Require(random != initial_random, "Selection did not advance the shared generator");

    // Broad sanity bounds, not a proof of uniformity: all 12 ordered pairs are allowed.
    for (std::size_t first = 0; first < counts.size(); ++first) {
        for (std::size_t second = 0; second < counts.size(); ++second) {
            if (first != second) {
                Require(counts[first][second] > 750 && counts[first][second] < 1250,
                        "Selection pair frequencies are unexpectedly uneven");
            }
        }
    }

    const std::vector<Solution> two_parents(2);
    for (int attempt = 0; attempt < 32; ++attempt) {
        const auto parents = selection->Select(two_parents, random);
        Require(parents.first + parents.second == 1, "Selection failed for two parents");
    }
    for (std::size_t size = 0; size < 2; ++size) {
        bool rejected = false;
        try {
            selection->Select(std::vector<Solution>(size), random);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        Require(rejected, "Selection must reject fewer than two parents");
    }
}

void CheckCrossoverInterval(const std::pair<Solution, Solution>& children)
{
    // With all-zero/all-one parents the exchanged interval is directly visible.
    Require(children.first.any(), "Crossover exchanged an empty interval");
    Require(!children.first.test(0) && !children.first.test(kCellCount - 1),
            "Crossover boundaries must be internal");
    Require(children.second == ~children.first, "Crossover offspring are not complementary");
    unsigned int transitions = 0;
    for (std::size_t index = 1; index < kCellCount; ++index) {
        if (children.first.test(index) != children.first.test(index - 1)) {
            ++transitions;
        }
    }
    Require(transitions == 2, "Crossover must exchange exactly one contiguous interval");
}

void TestTwoPointCrossover()
{
    const std::unique_ptr<ICrossover> crossover = std::make_unique<TwoPointCrossover>();
    const Solution zeros;
    const Solution ones = ~zeros;
    std::mt19937_64 random(1702);
    std::mt19937_64 replay(1702);
    const auto initial_random = random;

    for (int attempt = 0; attempt < 64; ++attempt) {
        const auto children = crossover->Cross(zeros, ones, 1.0, random);
        Require(children == crossover->Cross(zeros, ones, 1.0, replay),
                "Crossover replay differs");
        CheckCrossoverInterval(children);
    }
    Require(random != initial_random, "Crossover did not advance the shared generator");
    const auto copies = crossover->Cross(zeros, ones, 0.0, random);
    Require(copies.first == zeros && copies.second == ones, "Crossover at P=0 changed parents");

    unsigned int crossed = 0;
    for (int attempt = 0; attempt < 256; ++attempt) {
        const auto children = crossover->Cross(zeros, ones, 0.8, random);
        if (children.first.any()) {
            ++crossed;
            CheckCrossoverInterval(children);
        } else {
            Require(children.second == ones, "Skipped crossover did not copy both parents");
        }
    }
    Require(crossed > 160 && crossed < 240, "Crossover probability is unexpectedly off 0.8");

    Solution first_parent;
    Solution second_parent;
    for (std::size_t index = 0; index < kCellCount; ++index) {
        first_parent.set(index, index % 3 == 0);
        second_parent.set(index, index % 5 == 1);
    }
    const Solution first_before = first_parent;
    const Solution second_before = second_parent;
    auto children = crossover->Cross(first_parent, second_parent, 1.0, random);
    for (std::size_t index = 0; index < kCellCount; ++index) {
        const unsigned int parent_sum = static_cast<unsigned int>(first_parent.test(index))
            + static_cast<unsigned int>(second_parent.test(index));
        const unsigned int child_sum = static_cast<unsigned int>(children.first.test(index))
            + static_cast<unsigned int>(children.second.test(index));
        Require(parent_sum == child_sum, "Crossover did not preserve the parental bits at a locus");
    }
    const Solution saved_second = children.second;
    children.first.flip();
    Require(first_parent == first_before && second_parent == second_before,
            "Changing an offspring modified its parents");
    Require(children.second == saved_second, "Crossover offspring share mutable state");

    const auto identical = crossover->Cross(first_parent, first_parent, 1.0, random);
    Require(identical.first == first_parent && identical.second == first_parent,
            "Crossover changed identical parents");
}

void TestSwapMutation()
{
    const std::unique_ptr<IMutation> mutation = std::make_unique<SwapMutation>();
    Solution original;
    for (std::size_t index = 0; index < kCellCount; ++index) {
        original.set(index, index % 3 == 0);
    }
    std::mt19937_64 random(1703);
    const auto initial_random = random;
    Solution untouched = original;
    mutation->Mutate(untouched, 0.0, random);
    Require(untouched == original, "Mutation at P=0 changed the solution");

    bool changed = false;
    for (double probability : {0.0004, 0.25, 1.0}) {
        for (int attempt = 0; attempt < 16; ++attempt) {
            Solution offspring = original;
            mutation->Mutate(offspring, probability, random);
            Require(offspring.count() == original.count(), "Swap mutation changed the number of ones");
            if (probability == 1.0 && offspring != original) {
                changed = true;
            }
        }
    }
    Require(changed, "Mutation at P=1 never changed a mixed solution");
    Require(random != initial_random, "Mutation did not advance the shared generator");

    Solution zeros;
    Solution ones = ~zeros;
    mutation->Mutate(zeros, 1.0, random);
    mutation->Mutate(ones, 1.0, random);
    Require(zeros.none() && ones.all(), "Swapping equal bits must preserve a uniform solution");

    Solution single;
    single.set(0);
    mutation->Mutate(single, 1.0, random);
    Require(single.count() == 1, "Mutation did not preserve a single live cell");

    std::mt19937_64 first_random(1704);
    std::mt19937_64 second_random(1704);
    Solution first = original;
    Solution second = original;
    for (int attempt = 0; attempt < 8; ++attempt) {
        mutation->Mutate(first, 0.25, first_random);
        mutation->Mutate(second, 0.25, second_random);
        Require(first == second && first_random == second_random, "Mutation replay differs");
    }
    Require(original.count() == (kCellCount + 2) / 3, "Mutation modified the parent copy");
}

} // namespace

int main()
{
    try {
        TestSolutionCopies();
        TestLifeFitness();
        TestRandomSelection();
        TestTwoPointCrossover();
        TestSwapMutation();
        std::cout << "PASS: solution representation, copy independence, interfaces, "
                     "100-step fitness, feasibility, penalty, S1/C2/M2, seeded replay.\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
