#ifndef HW3_LIFE_FITNESS_HPP
#define HW3_LIFE_FITNESS_HPP

#include "fitness.hpp"

class LifeFitness final : public IFitness {
public:
    // Counts live cells after 100 steps and checks whether step 101 changes the field.
    // Stationary results receive a penalty of 2501; the input is left unchanged.
    Evaluation Evaluate(const Solution& solution) const override;
};

#endif // HW3_LIFE_FITNESS_HPP
