#ifndef HW3_FITNESS_HPP
#define HW3_FITNESS_HPP

#include "solution.hpp"

class IFitness {
public:
    virtual ~IFitness() = default;

    // Evaluates a solution without changing its initial field.
    // An infeasible solution is reported through Evaluation, not an exception.
    virtual Evaluation Evaluate(const Solution& solution) const = 0;
};

#endif // HW3_FITNESS_HPP
