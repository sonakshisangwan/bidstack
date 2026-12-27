#pragma once
#include "Types.hpp"

namespace bidstack {

struct Trade {
    OrderId buyOrderId;
    OrderId sellOrderId;
    Price price;
    Quantity quantity;
};

} // namespace bidstack