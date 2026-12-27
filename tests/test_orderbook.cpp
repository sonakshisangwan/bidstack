#include "OrderBook.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace bidstack;

namespace {

void testExactMatch() {
    OrderBook book;
    auto t1 = book.addOrder({1, Side::Sell, OrderType::Limit, 10050, 10});
    assert(t1.empty());
    assert(book.getOrderCount() == 1);

    auto t2 = book.addOrder({2, Side::Buy, OrderType::Limit, 10050, 10});
    assert(t2.size() == 1);
    assert(t2[0].buyOrderId == 2);
    assert(t2[0].sellOrderId == 1);
    assert(t2[0].price == 10050);
    assert(t2[0].quantity == 10);
    assert(book.getOrderCount() == 0);
    assert(book.getTrades().size() == 1);

    std::cout << "[PASS] testExactMatch\n";
}

void testPartialFill() {
    OrderBook book;
    auto t1 = book.addOrder({1, Side::Sell, OrderType::Limit, 10050, 10});
    assert(t1.empty());

    auto t2 = book.addOrder({2, Side::Buy, OrderType::Limit, 10050, 15});
    assert(t2.size() == 1);
    assert(t2[0].buyOrderId == 2);
    assert(t2[0].sellOrderId == 1);
    assert(t2[0].price == 10050);
    assert(t2[0].quantity == 10);
    assert(book.getOrderCount() == 1);

    // Verify remaining 5 units of Buy #2 can match a subsequent Sell #3 of 5
    auto t3 = book.addOrder({3, Side::Sell, OrderType::Limit, 10050, 5});
    assert(t3.size() == 1);
    assert(t3[0].buyOrderId == 2);
    assert(t3[0].sellOrderId == 3);
    assert(t3[0].quantity == 5);
    assert(book.getOrderCount() == 0);

    std::cout << "[PASS] testPartialFill\n";
}

void testPricePriority() {
    OrderBook book;
    book.addOrder({1, Side::Sell, OrderType::Limit, 10200, 10});
    book.addOrder({2, Side::Sell, OrderType::Limit, 10000, 10});
    assert(book.getOrderCount() == 2);

    auto trades = book.addOrder({3, Side::Buy, OrderType::Limit, 10500, 10});
    assert(trades.size() == 1);
    assert(trades[0].buyOrderId == 3);
    assert(trades[0].sellOrderId == 2);
    assert(trades[0].price == 10000);
    assert(trades[0].quantity == 10);
    assert(book.getOrderCount() == 1);

    std::cout << "[PASS] testPricePriority\n";
}

void testTimePriorityFIFO() {
    OrderBook book;
    book.addOrder({1, Side::Buy, OrderType::Limit, 10000, 10});
    book.addOrder({2, Side::Buy, OrderType::Limit, 10000, 10});
    assert(book.getOrderCount() == 2);

    auto trades = book.addOrder({3, Side::Sell, OrderType::Limit, 10000, 10});
    assert(trades.size() == 1);
    assert(trades[0].buyOrderId == 1);
    assert(trades[0].sellOrderId == 3);
    assert(trades[0].price == 10000);
    assert(trades[0].quantity == 10);
    assert(book.getOrderCount() == 1);

    // Next sell should match Order #2
    auto trades2 = book.addOrder({4, Side::Sell, OrderType::Limit, 10000, 10});
    assert(trades2.size() == 1);
    assert(trades2[0].buyOrderId == 2);
    assert(trades2[0].sellOrderId == 4);
    assert(book.getOrderCount() == 0);

    std::cout << "[PASS] testTimePriorityFIFO\n";
}

void testCancelOrder() {
    OrderBook book;
    book.addOrder({1, Side::Sell, OrderType::Limit, 10050, 10});
    assert(book.getOrderCount() == 1);

    const bool cancelled = book.cancelOrder(1);
    assert(cancelled == true);
    assert(book.getOrderCount() == 0);

    // Verify cancelled order cannot be matched
    auto trades = book.addOrder({2, Side::Buy, OrderType::Limit, 10050, 10});
    assert(trades.empty());
    assert(book.getOrderCount() == 1);

    // Canceling a missing ID returns false
    assert(book.cancelOrder(999) == false);
    assert(book.cancelOrder(1) == false);

    std::cout << "[PASS] testCancelOrder\n";
}

void testMarketOrderSweep() {
    OrderBook book;
    book.addOrder({1, Side::Sell, OrderType::Limit, 10000, 10});
    book.addOrder({2, Side::Sell, OrderType::Limit, 10100, 15});
    assert(book.getOrderCount() == 2);

    auto trades = book.addOrder({3, Side::Buy, OrderType::Market, 0, 25});
    assert(trades.size() == 2);

    assert(trades[0].buyOrderId == 3);
    assert(trades[0].sellOrderId == 1);
    assert(trades[0].price == 10000);
    assert(trades[0].quantity == 10);

    assert(trades[1].buyOrderId == 3);
    assert(trades[1].sellOrderId == 2);
    assert(trades[1].price == 10100);
    assert(trades[1].quantity == 15);

    assert(book.getOrderCount() == 0);

    // Unfilled portion of a market order does not rest on the book
    auto trades2 = book.addOrder({4, Side::Buy, OrderType::Market, 0, 10});
    assert(trades2.empty());
    assert(book.getOrderCount() == 0);

    std::cout << "[PASS] testMarketOrderSweep\n";
}

void testDuplicateOrderIdThrows() {
    OrderBook book;
    book.addOrder({42, Side::Buy, OrderType::Limit, 10000, 10});

    bool threw = false;
    try {
        book.addOrder({42, Side::Sell, OrderType::Limit, 10100, 5});
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    assert(threw);
    assert(book.getOrderCount() == 1);

    std::cout << "[PASS] testDuplicateOrderIdThrows\n";
}

} // namespace

int main() {
    testExactMatch();
    testPartialFill();
    testPricePriority();
    testTimePriorityFIFO();
    testCancelOrder();
    testMarketOrderSweep();
    testDuplicateOrderIdThrows();

    std::cout << "All tests passed!\n";
    return 0;
}
