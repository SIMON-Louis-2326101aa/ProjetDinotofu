#include "entity/Entity.hpp"

#include <cassert>

int main()
{
    Entity first("Premier", "allié", 100, 5, 10, 15, 0, 0);
    Entity second("Second", "allié", 100, 5, 10, 15, 0, 0);

    first.startProvocation(2);
    second.startProvocation(3);
    assert(first.isProvoking());
    assert(second.isProvoking());
    assert(first.getProvocationPriority() > 0);
    assert(second.getProvocationPriority() > first.getProvocationPriority());

    const auto firstPriority = first.getProvocationPriority();
    first.startProvocation(4);
    assert(first.getProvocationPriority() == firstPriority);

    first.decreaseProvocationTurn();
    assert(first.isProvoking());
    first.clearProvocation();
    assert(!first.isProvoking());
    assert(first.getProvocationPriority() == 0);
    assert(second.isProvoking());
    return 0;
}
