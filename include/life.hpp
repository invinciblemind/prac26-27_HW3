#ifndef HW3_LIFE_HPP
#define HW3_LIFE_HPP

#include "solution.hpp"

// Computes one simultaneous update of the 50x50 field.
// Cells outside the field are always dead; the input is left unchanged.
Solution LifeStep(const Solution& current);

#endif // HW3_LIFE_HPP
