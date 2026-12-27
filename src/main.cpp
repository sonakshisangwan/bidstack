#include <iostream>
#include "Order.hpp"
#include "Trade.hpp"

int main() {
    bidstack::Order buyOrder(1, bidstack::Side::Buy, bidstack::OrderType::Limit, 10050, 10);
    buyOrder.fill(4);

    std::cout << "Order #" << buyOrder.id
              << " | Remaining: " << buyOrder.remainingQuantity
              << " | Filled: " << (buyOrder.isFilled() ? "Yes" : "No") << "\n";
    return 0;
}