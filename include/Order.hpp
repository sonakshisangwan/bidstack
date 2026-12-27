#pragma once
#include "Types.hpp"
#include <stdexcept>

namespace bidstack {

struct Order {
    OrderId id;
    Side side;
    OrderType type;
    Price price;
    Quantity initialQuantity;
    Quantity remainingQuantity;

    Order(OrderId id, Side side, OrderType type, Price price, Quantity quantity)
        : id(id),
          side(side),
          type(type),
          price(price),
          initialQuantity(quantity),
          remainingQuantity(quantity) {}

    bool isFilled() const {
        return remainingQuantity == 0;
    }

    void fill(Quantity quantity) {
        if (quantity > remainingQuantity) {
            throw std::logic_error("Cannot fill more than remaining quantity");
        }
        remainingQuantity -= quantity;
    }
};

} // namespace bidstack