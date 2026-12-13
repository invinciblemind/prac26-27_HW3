#ifndef HW3_GA_HPP
#define HW3_GA_HPP

#include "fitness.hpp"
#include "operations.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <vector>

struct GAConfig {
    std::size_t population_size = 100;
    double initial_live_probability = 0.75;
    double crossover_probability = 0.8;
    double mutation_probability = 0.0004;
    int stagnation_limit = 50;
};

struct BestSolution {
    Solution solution;
    Evaluation evaluation;
};

class GeneticAlgorithm {
public:
    GeneticAlgorithm(GAConfig config, std::uint64_t seed,
                     std::unique_ptr<ISelection> selection,
                     std::unique_ptr<ICrossover> crossover,
                     std::unique_ptr<IMutation> mutation,
                     std::unique_ptr<IFitness> fitness);

    GeneticAlgorithm(const GeneticAlgorithm&) = delete;
    GeneticAlgorithm& operator=(const GeneticAlgorithm&) = delete;

    // Starts a fresh population and clears previous results and counters.
    // Repeated calls continue the owned generator's sequence without reseeding.
    // Returns an independent copy; nullopt means no feasible solution was found.
    std::optional<BestSolution> Run();
    std::size_t Generations() const noexcept;

private:
    void InitializePopulation();
    bool EvaluatePopulation();
    void CreateNextPopulation();

    GAConfig config_;
    std::unique_ptr<ISelection> selection_;
    std::unique_ptr<ICrossover> crossover_;
    std::unique_ptr<IMutation> mutation_;
    std::unique_ptr<IFitness> fitness_;
    std::mt19937_64 random_;
    std::vector<Solution> population_;
    std::vector<Solution> next_population_;
    std::vector<Evaluation> evaluations_;
    std::optional<BestSolution> best_;
    std::size_t generations_ = 0;
};

#endif // HW3_GA_HPP
