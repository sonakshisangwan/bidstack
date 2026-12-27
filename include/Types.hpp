#pragma once
#include <cstdint>

namespace bidstack {

using OrderId = uint64_t;
using Price = int64_t;      // Stored in ticks/cents (e.g., $100.50 -> 10050)
using Quantity = uint32_t;

enum class Side {
    Buy,
    Sell
};

enum class OrderType {
    Limit,
    Market
};

} // namespace bidstack