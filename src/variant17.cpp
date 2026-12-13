#include "variant17.hpp"

#include <algorithm>
#include <stdexcept>

namespace {

// Uniformly samples [0, count) excluding one index, without retrying.
// Preconditions: count >= 2 and excluded < count.
std::size_t OtherIndex(std::size_t excluded, std::size_t count,
                       std::mt19937_64& random)
{
    std::uniform_int_distribution<std::size_t> distribution(0, count - 2);
    const std::size_t index = distribution(random);
    return index >= excluded ? index + 1 : index;
}

} // namespace

std::pair<std::size_t, std::size_t> RandomSelection::Select(
    const std::vector<Solution>& population,
    std::mt19937_64& random) const
{
    if (population.size() < 2) {
        throw std::invalid_argument("RandomSelection requires at least two solutions");
    }

    std::uniform_int_distribution<std::size_t> distribution(0, population.size() - 1);
    const std::size_t first = distribution(random);
    const std::size_t second = OtherIndex(first, population.size(), random);
    return {first, second};
}

std::pair<Solution, Solution> TwoPointCrossover::Cross(
    const Solution& first_parent,
    const Solution& second_parent,
    double probability,
    std::mt19937_64& random) const
{
    Solution first_child = first_parent;
    Solution second_child = second_parent;
    std::bernoulli_distribution perform_crossover(probability);
    if (perform_crossover(random)) {
        // There are kCellCount - 1 internal boundaries, numbered 1..2499.
        std::uniform_int_distribution<std::size_t> boundary(1, kCellCount - 1);
        const std::size_t first = boundary(random);
        const std::size_t second = OtherIndex(first - 1, kCellCount - 1, random) + 1;
        const std::size_t left = std::min(first, second);
        const std::size_t right = std::max(first, second);

        for (std::size_t index = left; index < right; ++index) {
            first_child.set(index, second_parent.test(index));
            second_child.set(index, first_parent.test(index));
        }
    }
    return {first_child, second_child};
}

void SwapMutation::Mutate(Solution& offspring, double probability,
                          std::mt19937_64& random) const
{
    std::bernoulli_distribution perform_swap(probability);
    for (std::size_t index = 0; index < kCellCount; ++index) {
        if (perform_swap(random)) {
            const std::size_t partner = OtherIndex(index, kCellCount, random);
            // Read both values before writing: bitset references are proxies.
            const bool first = offspring.test(index);
            const bool second = offspring.test(partner);
            offspring.set(index, second);
            offspring.set(partner, first);
        }
    }
}
