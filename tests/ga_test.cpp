#include "fitness.hpp"
#include "ga.hpp"
#include "life_fitness.hpp"
#include "operations.hpp"
#include "output.hpp"
#include "solution.hpp"
#include "variant17.hpp"

#include <array>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <limits>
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
static_assert(!std::is_copy_constructible_v<GeneticAlgorithm>);
static_assert(!std::is_copy_assignable_v<GeneticAlgorithm>);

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

struct LoopTrace {
    explicit LoopTrace(GAConfig settings) : config(settings) {}

    GAConfig config;
    std::size_t selections = 0;
    std::size_t crossovers = 0;
    std::size_t mutations = 0;
    std::size_t evaluations = 0;
    int phase = 0; // 0: selection/evaluation, 1: crossover, 2/3: mutations.
    int destroyed = 0;
    const std::mt19937_64* generator = nullptr;
    std::vector<std::vector<Solution>> populations;
    std::function<void(Solution&, std::size_t)> mutate;
    std::function<Evaluation(std::size_t, std::size_t, const Solution&)> evaluate =
        [](std::size_t, std::size_t, const Solution&) { return Evaluation{10, true, 10}; };

    void ObserveGenerator(const std::mt19937_64& random)
    {
        if (generator == nullptr) {
            generator = &random;
        }
        Require(generator == &random, "GA operations received different generators");
    }
};

class LoopSelection final : public ISelection {
public:
    explicit LoopSelection(LoopTrace& trace) : trace_(trace) {}
    ~LoopSelection() override { ++trace_.destroyed; }

    std::pair<std::size_t, std::size_t> Select(
        const std::vector<Solution>& population, std::mt19937_64& random) const override
    {
        Require(trace_.phase == 0, "GA called selection out of order");
        Require(population == trace_.populations.back(),
                "GA modified the current population while producing offspring");
        trace_.ObserveGenerator(random);
        trace_.phase = 1;
        ++trace_.selections;
        return {0, 1};
    }

private:
    LoopTrace& trace_;
};

class LoopCrossover final : public ICrossover {
public:
    explicit LoopCrossover(LoopTrace& trace) : trace_(trace) {}
    ~LoopCrossover() override { ++trace_.destroyed; }

    std::pair<Solution, Solution> Cross(
        const Solution& first, const Solution& second, double probability,
        std::mt19937_64& random) const override
    {
        Require(trace_.phase == 1, "GA called crossover out of order");
        Require(probability == trace_.config.crossover_probability,
                "GA passed the wrong crossover probability");
        trace_.ObserveGenerator(random);
        trace_.phase = 2;
        ++trace_.crossovers;
        return {first, second}; // Simulates a skipped crossover.
    }

private:
    LoopTrace& trace_;
};

class LoopMutation final : public IMutation {
public:
    explicit LoopMutation(LoopTrace& trace) : trace_(trace) {}
    ~LoopMutation() override { ++trace_.destroyed; }

    void Mutate(Solution& child, double probability, std::mt19937_64& random) const override
    {
        Require(trace_.phase == 2 || trace_.phase == 3, "GA called mutation out of order");
        Require(probability == trace_.config.mutation_probability,
                "GA passed the wrong mutation probability");
        trace_.ObserveGenerator(random);
        if (trace_.mutate) {
            trace_.mutate(child, trace_.mutations);
        }
        ++trace_.mutations;
        trace_.phase = trace_.phase == 2 ? 3 : 0;
    }

private:
    LoopTrace& trace_;
};

class LoopFitness final : public IFitness {
public:
    explicit LoopFitness(LoopTrace& trace) : trace_(trace) {}
    ~LoopFitness() override { ++trace_.destroyed; }

    Evaluation Evaluate(const Solution& solution) const override
    {
        Require(trace_.phase == 0, "GA evaluated before finishing both mutations");
        const auto generation = trace_.evaluations / trace_.config.population_size;
        const auto index = trace_.evaluations % trace_.config.population_size;
        if (index == 0) {
            trace_.populations.emplace_back();
        }
        trace_.populations.back().push_back(solution);
        ++trace_.evaluations;
        return trace_.evaluate(generation, index, solution);
    }

private:
    LoopTrace& trace_;
};

GeneticAlgorithm MakeLoopAlgorithm(LoopTrace& trace)
{
    return GeneticAlgorithm(trace.config, 42,
        std::make_unique<LoopSelection>(trace), std::make_unique<LoopCrossover>(trace),
        std::make_unique<LoopMutation>(trace), std::make_unique<LoopFitness>(trace));
}

GeneticAlgorithm MakeRealAlgorithm(GAConfig config, std::uint64_t seed = 42)
{
    return GeneticAlgorithm(config, seed,
        std::make_unique<RandomSelection>(), std::make_unique<TwoPointCrossover>(),
        std::make_unique<SwapMutation>(), std::make_unique<LifeFitness>());
}

void CheckLoopCounts(const LoopTrace& trace, std::size_t generations)
{
    const auto size = trace.config.population_size;
    Require(trace.selections == generations * size / 2, "Wrong number of selections");
    Require(trace.crossovers == trace.selections, "Wrong number of crossovers");
    Require(trace.mutations == generations * size, "Both children must be mutated");
    Require(trace.evaluations == (generations + 1) * size,
            "Every initial solution and offspring must be evaluated exactly once");
    Require(trace.populations.size() == generations + 1 && trace.phase == 0,
            "GA left an incomplete generation");
    for (const auto& population : trace.populations) {
        Require(population.size() == size, "GA changed the population size");
    }
}

void MarkGenerations(LoopTrace& trace)
{
    trace.mutate = [&trace](Solution& child, std::size_t call) {
        child.reset();
        child.set(call / trace.config.population_size + 1);
    };
}

void TestDefaultLoop()
{
    LoopTrace trace(GAConfig{});
    trace.evaluate = [](std::size_t generation, std::size_t index, const Solution&) {
        const std::size_t criterion = generation == 0 && index == 99 ? 9 : 10;
        return Evaluation{criterion, true, criterion};
    };
    auto algorithm = MakeLoopAlgorithm(trace);
    Require(algorithm.Generations() == 0, "New GA has a nonzero generation count");
    const auto result = algorithm.Run();
    Require(algorithm.Generations() == 50, "Default stagnation limit must be 50");
    CheckLoopCounts(trace, 50);
    Require(trace.populations.front().size() == 100, "Default population must contain 100 solutions");
    Require(result && result->evaluation.criterion == 9
            && result->solution == trace.populations.front().back(),
            "GA did not evaluate or retain the best member of the initial population");
    std::size_t live_cells = 0;
    for (const auto& solution : trace.populations.front()) {
        live_cells += solution.count();
    }
    Require(live_cells > 180000 && live_cells < 195000,
            "Initial live-cell probability is unexpectedly far from 0.75");
    Require(trace.populations.front()[0] != trace.populations.front()[1],
            "Initial population reused the same random solution");
}

void TestGlobalBestAndReplacement()
{
    GAConfig config;
    config.population_size = 4;
    config.stagnation_limit = 3;
    config.initial_live_probability = 0.0;
    LoopTrace trace(config);
    MarkGenerations(trace);
    trace.evaluate = [](std::size_t generation, std::size_t, const Solution&) {
        const std::array<std::size_t, 4> criteria{{5, 9, 7, 8}};
        const auto criterion = criteria.at(generation);
        return Evaluation{criterion, true, criterion};
    };
    auto algorithm = MakeLoopAlgorithm(trace);
    const auto result = algorithm.Run();
    Require(algorithm.Generations() == 3, "GA compared against the previous generation instead of global best");
    CheckLoopCounts(trace, 3);
    Require(result && result->solution.none() && result->evaluation.criterion == 5,
            "GA lost the best solution when replacing the population");
    for (std::size_t generation = 1; generation < trace.populations.size(); ++generation) {
        Solution expected;
        expected.set(generation);
        for (const auto& solution : trace.populations[generation]) {
            Require(solution == expected, "GA reinserted an elite or retained an old parent");
        }
    }
}

void TestImprovementAndTies()
{
    GAConfig config;
    config.population_size = 4;
    config.stagnation_limit = 3;
    LoopTrace trace(config);
    MarkGenerations(trace);
    trace.evaluate = [](std::size_t generation, std::size_t, const Solution&) {
        const std::array<std::size_t, 6> criteria{{10, 10, 8, 8, 9, 8}};
        const auto criterion = criteria.at(generation);
        return Evaluation{criterion, true, criterion};
    };
    auto algorithm = MakeLoopAlgorithm(trace);
    const auto result = algorithm.Run();
    Require(algorithm.Generations() == 5, "Strict improvement must reset stagnation; a tie must not");
    CheckLoopCounts(trace, 5);
    Solution expected;
    expected.set(2);
    Require(result && result->solution == expected && result->evaluation.criterion == 8,
            "Tied solutions replaced the first best solution or its copy was modified");
}

void TestFeasibilityInLoop()
{
    GAConfig config;
    config.population_size = 4;
    config.stagnation_limit = 3;
    LoopTrace trace(config);
    trace.evaluate = [](std::size_t, std::size_t, const Solution&) {
        return Evaluation{0, false, 2501};
    };
    auto unsuccessful = MakeLoopAlgorithm(trace);
    Require(!unsuccessful.Run(), "An infeasible solution became the result");
    Require(unsuccessful.Generations() == 3, "GA must also stop when no feasible solution exists");
    CheckLoopCounts(trace, 3);

    LoopTrace delayed(config);
    MarkGenerations(delayed);
    delayed.evaluate = [](std::size_t generation, std::size_t, const Solution&) {
        return generation == 3 ? Evaluation{5, true, 5} : Evaluation{0, false, 2501};
    };
    auto successful = MakeLoopAlgorithm(delayed);
    const auto result = successful.Run();
    Require(successful.Generations() == 6, "First feasible solution must reset stagnation even at the limit");
    CheckLoopCounts(delayed, 6);
    Solution expected;
    expected.set(3);
    Require(result && result->evaluation.feasible && result->evaluation.criterion == 5
            && result->solution == expected, "Infeasible offspring displaced the saved feasible result");
}

void TestInitializationAndRunReset()
{
    for (double probability : {0.0, 1.0}) {
        GAConfig config;
        config.population_size = 2;
        config.stagnation_limit = 1;
        config.initial_live_probability = probability;
        LoopTrace trace(config);
        auto algorithm = MakeLoopAlgorithm(trace);
        algorithm.Run();
        for (const auto& solution : trace.populations.front()) {
            Require(probability == 0.0 ? solution.none() : solution.all(),
                    "Initial probability endpoint is incorrect");
        }
    }

    GAConfig config;
    config.population_size = 4;
    config.stagnation_limit = 2;
    LoopTrace trace(config);
    std::optional<BestSolution> saved;
    Solution before;
    {
        auto algorithm = MakeLoopAlgorithm(trace);
        saved = algorithm.Run();
        Require(saved.has_value(), "First run should find a feasible result");
        before = saved->solution;
        const auto first_initial = trace.populations.front();
        trace = LoopTrace(config);
        trace.evaluate = [](std::size_t, std::size_t, const Solution&) {
            return Evaluation{0, false, 2501};
        };
        Require(!algorithm.Run(), "Repeated Run retained the previous best solution");
        Require(algorithm.Generations() == 2, "Repeated Run retained its generation counter");
        CheckLoopCounts(trace, 2);
        Require(trace.populations.front() != first_initial, "Repeated Run reseeded the generator");
    }
    Require(trace.destroyed == 4, "GA did not exclusively own and destroy all four dependencies");
    Require(saved && saved->solution == before, "Returned result depends on GA lifetime or later runs");
}

void TestInvalidGAConfiguration()
{
    const auto rejected = [](const GAConfig& config) {
        bool invalid = false;
        try {
            auto algorithm = MakeRealAlgorithm(config);
        } catch (const std::invalid_argument&) {
            invalid = true;
        }
        Require(invalid, "GA accepted an invalid configuration");
    };
    for (std::size_t size : {0U, 1U, 3U}) {
        GAConfig config;
        config.population_size = size;
        rejected(config);
    }
    for (int limit : {0, -1}) {
        GAConfig config;
        config.stagnation_limit = limit;
        rejected(config);
    }
    for (double GAConfig::* member : {&GAConfig::initial_live_probability,
                                      &GAConfig::crossover_probability,
                                      &GAConfig::mutation_probability}) {
        for (double probability : {-0.1, 1.1, std::numeric_limits<double>::infinity(),
                                    -std::numeric_limits<double>::infinity(),
                                    std::numeric_limits<double>::quiet_NaN()}) {
            GAConfig config;
            config.*member = probability;
            rejected(config);
        }
        for (double probability : {0.0, 1.0}) {
            GAConfig config;
            config.*member = probability;
            auto algorithm = MakeRealAlgorithm(config);
        }
    }
    for (int missing = 0; missing < 4; ++missing) {
        std::unique_ptr<ISelection> selection = std::make_unique<RandomSelection>();
        std::unique_ptr<ICrossover> crossover = std::make_unique<TwoPointCrossover>();
        std::unique_ptr<IMutation> mutation = std::make_unique<SwapMutation>();
        std::unique_ptr<IFitness> fitness = std::make_unique<LifeFitness>();
        if (missing == 0) selection.reset();
        if (missing == 1) crossover.reset();
        if (missing == 2) mutation.reset();
        if (missing == 3) fitness.reset();
        bool invalid = false;
        try {
            GeneticAlgorithm algorithm(GAConfig{}, 42, std::move(selection),
                std::move(crossover), std::move(mutation), std::move(fitness));
        } catch (const std::invalid_argument&) {
            invalid = true;
        }
        Require(invalid, "GA accepted a null dependency");
    }
}

void TestRealGAReplay()
{
    GAConfig config;
    config.population_size = 4;
    config.stagnation_limit = 2;
    config.initial_live_probability = 0.3;
    auto first = MakeRealAlgorithm(config, 1706);
    auto second = MakeRealAlgorithm(config, 1706);
    const auto first_result = first.Run();
    const auto second_result = second.Run();
    Require(first_result && second_result, "Short real GA runs found no feasible solution");
    Require(first.Generations() == second.Generations()
            && first_result->solution == second_result->solution
            && first_result->evaluation.criterion == second_result->evaluation.criterion,
            "Full GA runs with the same seed differ");
    const LifeFitness fitness;
    ExpectEvaluation(fitness, first_result->solution, first_result->evaluation,
                     "Recomputed GA result");
}

class TemporaryOutputDirectory {
public:
    TemporaryOutputDirectory()
    {
        path = std::filesystem::temp_directory_path()
            / ("hw3-output-test-" + std::to_string(std::random_device{}()));
        Require(std::filesystem::create_directory(path), "Cannot create temporary test directory");
    }
    ~TemporaryOutputDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
    TemporaryOutputDirectory(const TemporaryOutputDirectory&) = delete;
    TemporaryOutputDirectory& operator=(const TemporaryOutputDirectory&) = delete;
    std::filesystem::path path;
};

std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);
    Require(input.is_open(), "Cannot read saved field");
    const std::string contents{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    Require(!input.bad(), "Saved field read failed");
    return contents;
}

void TestOutput()
{
    TemporaryOutputDirectory temporary;
    const auto directory = temporary.path / u8"поля с пробелами";
    const Solution initial = Pattern({{0, 0}, {25, 24}, {25, 25}, {25, 26}});
    SaveRunFields(initial, directory, 9, 10);
    std::string expected_initial;
    std::string expected_after100;
    for (std::size_t row = 0; row < 50; ++row) {
        for (std::size_t col = 0; col < 50; ++col) {
            const bool blinker = row == 25 && col >= 24 && col <= 26;
            expected_initial += blinker || (row == 0 && col == 0) ? u8"Х" : "-";
            expected_after100 += blinker ? u8"Х" : "-";
        }
        expected_initial += '\n';
        expected_after100 += '\n';
    }
    Require(ReadFile(directory / "series_9_run_10_sol.txt") == expected_initial,
            "Initial field format, orientation, UTF-8 or filename is incorrect");
    Require(ReadFile(directory / "series_9_run_10_sol_after100.txt") == expected_after100,
            "State after 100 steps or its format is incorrect");
    Require(initial.count() == 4 && initial.test(0), "Saving modified the initial field");

    // Replacing an existing result must truncate it, not append to it.
    SaveRunFields(Solution{}, directory, 9, 10);
    const std::string empty = [] {
        std::string text;
        for (int row = 0; row < 50; ++row) text += std::string(50, '-') + '\n';
        return text;
    }();
    Require(ReadFile(directory / "series_9_run_10_sol.txt") == empty
            && ReadFile(directory / "series_9_run_10_sol_after100.txt") == empty,
            "Saving did not replace previous files");

    const auto not_directory = temporary.path / "regular_file";
    { std::ofstream file(not_directory); file << "occupied"; }
    bool rejected = false;
    try { SaveRunFields(initial, not_directory, 0, 1); }
    catch (const std::runtime_error&) { rejected = true; }
    Require(rejected, "Output directory creation failure was ignored");

    for (const auto* suffix : {"_sol.txt", "_sol_after100.txt"}) {
        const auto blocked = directory / (std::string("series_0_run_1") + suffix);
        std::filesystem::create_directory(blocked);
        rejected = false;
        try { SaveRunFields(initial, directory, 0, 1); }
        catch (const std::runtime_error&) { rejected = true; }
        Require(rejected, "Field file open failure was ignored");
        std::filesystem::remove_all(blocked);
    }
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
        TestDefaultLoop();
        TestGlobalBestAndReplacement();
        TestImprovementAndTies();
        TestFeasibilityInLoop();
        TestInitializationAndRunReset();
        TestInvalidGAConfiguration();
        TestRealGAReplay();
        TestOutput();
        std::cout << "PASS: solution representation, copy independence, interfaces, "
                     "100-step fitness, S1/C2/M2, GA loop, seeded replay, UTF-8 output.\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
