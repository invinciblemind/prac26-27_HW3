#include "life_fitness.hpp"

#include "life.hpp"

namespace {

constexpr std::size_t kEvaluationSteps = 100;
constexpr std::size_t kStationaryPenalty = kCellCount + 1;

} // namespace

Evaluation LifeFitness::Evaluate(const Solution& solution) const
{
    Solution state = solution;
    for (std::size_t step = 0; step < kEvaluationSteps; ++step) {
        state = LifeStep(state);
    }

    const std::size_t criterion = state.count();
    const Solution next = LifeStep(state);
    const bool feasible = state != next;
    const std::size_t penalized_value = criterion + (feasible ? 0 : kStationaryPenalty);

    return Evaluation{criterion, feasible, penalized_value};
}
