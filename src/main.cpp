#include "OrderBook.hpp"
#include <iostream>

int main() {
    bidstack::OrderBook book;

    // Resting sell order: 10 units @ 10050 ($100.50)
    book.addOrder({1, bidstack::Side::Sell, bidstack::OrderType::Limit, 10050, 10});

    // Incoming buy order: 15 units @ 10050 -> fills 10, rests 5
    auto trades = book.addOrder({2, bidstack::Side::Buy, bidstack::OrderType::Limit, 10050, 15});

    std::cout << "Trades executed: " << trades.size() << "\n";
    for (const auto& t : trades) {
        std::cout << "  Buy #" << t.buyOrderId
                  << " matched Sell #" << t.sellOrderId
                  << " | Qty: " << t.quantity
                  << " @ " << t.price << "\n";
    }

    std::cout << "Active resting orders: " << book.getOrderCount() << "\n";
    std::cout << "Cancel Order #2: " << (book.cancelOrder(2) ? "Success" : "Failed") << "\n";
    std::cout << "Active resting orders: " << book.getOrderCount() << "\n";

    return 0;
}