#include "ga.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace {

void ValidateProbability(double probability)
{
    if (!std::isfinite(probability) || probability < 0.0 || probability > 1.0) {
        throw std::invalid_argument("GA probabilities must be finite and belong to [0, 1]");
    }
}

} // namespace

GeneticAlgorithm::GeneticAlgorithm(GAConfig config, std::uint64_t seed,
                                 std::unique_ptr<ISelection> selection,
                                 std::unique_ptr<ICrossover> crossover,
                                 std::unique_ptr<IMutation> mutation,
                                 std::unique_ptr<IFitness> fitness)
    : config_(config),
      selection_(std::move(selection)),
      crossover_(std::move(crossover)),
      mutation_(std::move(mutation)),
      fitness_(std::move(fitness)),
      random_(seed)
{
    if (!selection_ || !crossover_ || !mutation_ || !fitness_) {
        throw std::invalid_argument("GA requires non-null operations and fitness");
    }
    if (config_.population_size < 2 || config_.population_size % 2 != 0) {
        throw std::invalid_argument("GA population size must be even and at least two");
    }
    if (config_.stagnation_limit <= 0) {
        throw std::invalid_argument("GA stagnation limit must be positive");
    }
    ValidateProbability(config_.initial_live_probability);
    ValidateProbability(config_.crossover_probability);
    ValidateProbability(config_.mutation_probability);
}

void GeneticAlgorithm::InitializePopulation()
{
    population_.clear();
    population_.resize(config_.population_size);
    next_population_.clear();
    next_population_.reserve(config_.population_size);
    evaluations_.clear();
    evaluations_.reserve(config_.population_size);

    std::bernoulli_distribution alive(config_.initial_live_probability);
    for (auto& solution : population_) {
        for (std::size_t bit = 0; bit < kCellCount; ++bit) {
            solution.set(bit, alive(random_));
        }
    }
}

bool GeneticAlgorithm::EvaluatePopulation()
{
    bool improved = false;
    evaluations_.clear();
    for (const auto& solution : population_) {
        const Evaluation evaluation = fitness_->Evaluate(solution);
        evaluations_.push_back(evaluation);
        if (evaluation.feasible
            && (!best_ || evaluation.criterion < best_->evaluation.criterion)) {
            best_ = BestSolution{solution, evaluation};
            improved = true;
        }
    }
    return improved;
}

void GeneticAlgorithm::CreateNextPopulation()
{
    next_population_.clear();
    for (std::size_t pair = 0; pair < config_.population_size / 2; ++pair) {
        const auto parents = selection_->Select(population_, random_);
        auto children = crossover_->Cross(population_.at(parents.first),
                                          population_.at(parents.second),
                                          config_.crossover_probability, random_);
        mutation_->Mutate(children.first, config_.mutation_probability, random_);
        mutation_->Mutate(children.second, config_.mutation_probability, random_);
        next_population_.push_back(std::move(children.first));
        next_population_.push_back(std::move(children.second));
    }
    population_.swap(next_population_);
}

std::optional<BestSolution> GeneticAlgorithm::Run()
{
    best_.reset();
    generations_ = 0;
    InitializePopulation();
    EvaluatePopulation();

    int stagnant_generations = 0;
    while (stagnant_generations < config_.stagnation_limit) {
        CreateNextPopulation();
        ++generations_;
        if (EvaluatePopulation()) {
            stagnant_generations = 0;
        } else {
            ++stagnant_generations;
        }
    }
    return best_;
}

std::size_t GeneticAlgorithm::Generations() const noexcept
{
    return generations_;
}
