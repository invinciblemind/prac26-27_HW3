#include "fitness.hpp"
#include "operations.hpp"
#include "solution.hpp"

#include <cstdlib>
#include <iostream>
#include <type_traits>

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

int main()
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
            std::cerr << "FAIL: changing an offspring modified its parent or saved copy.\n";
            return EXIT_FAILURE;
        }
    }

    if (saved.count() != 2 || !saved.test(CellIndex(0, 0))
        || !saved.test(CellIndex(49, 49))) {
        std::cerr << "FAIL: saved solution did not survive its parent's lifetime.\n";
        return EXIT_FAILURE;
    }

    std::cout << "PASS: solution representation, copy independence, interface declarations.\n";
    return EXIT_SUCCESS;
}
