#ifndef HW3_OPERATIONS_HPP
#define HW3_OPERATIONS_HPP

#include "solution.hpp"

#include <cstddef>
#include <random>
#include <utility>
#include <vector>

class ISelection {
public:
    virtual ~ISelection() = default;

    // Returns indices in the current population; does not modify its solutions.
    // Precondition: population contains at least two solutions.
    virtual std::pair<std::size_t, std::size_t> Select(
        const std::vector<Solution>& population,
        std::mt19937_64& random) const = 0;
};

class ICrossover {
public:
    virtual ~ICrossover() = default;

    // Returns independent offspring values, leaving both parents unchanged.
    // If crossover is skipped, returns copies of the parents.
    // Precondition: probability is finite and belongs to [0, 1].
    virtual std::pair<Solution, Solution> Cross(
        const Solution& first_parent,
        const Solution& second_parent,
        double probability,
        std::mt19937_64& random) const = 0;
};

class IMutation {
public:
    virtual ~IMutation() = default;

    // Changes the supplied offspring in place.
    // Precondition: probability is finite and belongs to [0, 1].
    virtual void Mutate(
        Solution& offspring,
        double probability,
        std::mt19937_64& random) const = 0;
};

#endif // HW3_OPERATIONS_HPP
