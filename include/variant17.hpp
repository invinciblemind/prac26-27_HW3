#ifndef HW3_VARIANT17_HPP
#define HW3_VARIANT17_HPP

#include "operations.hpp"

class RandomSelection final : public ISelection {
public:
    std::pair<std::size_t, std::size_t> Select(
        const std::vector<Solution>& population,
        std::mt19937_64& random) const override;
};

class TwoPointCrossover final : public ICrossover {
public:
    // Exchanges [left, right) between two distinct internal boundaries.
    std::pair<Solution, Solution> Cross(
        const Solution& first_parent,
        const Solution& second_parent,
        double probability,
        std::mt19937_64& random) const override;
};

class SwapMutation final : public IMutation {
public:
    // Each position independently initiates a swap with probability Pmut.
    // Swaps are sequential; each partner differs from the initiating position.
    void Mutate(
        Solution& offspring,
        double probability,
        std::mt19937_64& random) const override;
};

#endif // HW3_VARIANT17_HPP
