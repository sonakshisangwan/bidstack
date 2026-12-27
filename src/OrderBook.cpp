#include "OrderBook.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace bidstack {

namespace {

template <typename BookMap, typename CanMatchPrice, typename LookupMap>
std::vector<Trade> matchAgainstBook(
    Order& incoming,
    BookMap& oppositeBook,
    CanMatchPrice canMatchPrice,
    LookupMap& orderLookup,
    std::vector<Trade>& allTrades) {
    std::vector<Trade> executedTrades;

    while (!incoming.isFilled() && !oppositeBook.empty()) {
        auto levelIt = oppositeBook.begin();
        const Price bestPrice = levelIt->first;
        if (incoming.type == OrderType::Limit && !canMatchPrice(bestPrice, incoming.price)) {
            break;
        }

        auto& ordersAtLevel = levelIt->second;
        while (!incoming.isFilled() && !ordersAtLevel.empty()) {
            Order& resting = ordersAtLevel.front();
            const Quantity tradeQty = std::min(incoming.remainingQuantity, resting.remainingQuantity);

            incoming.fill(tradeQty);
            resting.fill(tradeQty);

            const OrderId buyId = (incoming.side == Side::Buy) ? incoming.id : resting.id;
            const OrderId sellId = (incoming.side == Side::Sell) ? incoming.id : resting.id;
            const Trade trade{buyId, sellId, bestPrice, tradeQty};

            executedTrades.push_back(trade);
            allTrades.push_back(trade);

            if (resting.isFilled()) {
                orderLookup.erase(resting.id);
                ordersAtLevel.pop_front();
            }
        }

        if (ordersAtLevel.empty()) {
            oppositeBook.erase(levelIt);
        }
    }

    return executedTrades;
}

template <typename BookMap, typename LookupMap>
void insertRestingOrder(
    const Order& order,
    BookMap& book,
    LookupMap& orderLookup) {
    auto& ordersAtLevel = book[order.price];
    ordersAtLevel.push_back(order);
    const auto it = std::prev(ordersAtLevel.end());
    using OrderLocationType = typename LookupMap::mapped_type;
    orderLookup.emplace(order.id, OrderLocationType{order.side, order.price, it});
}

template <typename BookMap>
void eraseRestingOrder(
    BookMap& book,
    Price price,
    std::list<Order>::iterator orderIt) {
    auto levelIt = book.find(price);
    if (levelIt == book.end()) {
        return;
    }
    levelIt->second.erase(orderIt);
    if (levelIt->second.empty()) {
        book.erase(levelIt);
    }
}

template <typename BookMap>
void writeBookSideCSV(
    std::ofstream& out,
    const char* sideName,
    const BookMap& book) {
    for (const auto& [price, orders] : book) {
        std::uint64_t totalQuantity = 0;
        for (const auto& order : orders) {
            totalQuantity += order.remainingQuantity;
        }
        out << sideName << "," << price << "," << totalQuantity << "," << orders.size() << "\n";
    }
}

} // namespace

std::vector<Trade> OrderBook::addOrder(Order order) {
    if (order.remainingQuantity == 0) {
        return {};
    }
    if (orderLookup_.find(order.id) != orderLookup_.end()) {
        throw std::invalid_argument("Duplicate order ID");
    }

    std::vector<Trade> executedTrades = (order.side == Side::Buy)
        ? matchBuyOrder(order)
        : matchSellOrder(order);

    // Only unfilled limit orders rest on the book; unfilled market remainders expire.
    if (order.type == OrderType::Limit && !order.isFilled()) {
        if (order.side == Side::Buy) {
            insertRestingOrder(order, bids_, orderLookup_);
        } else {
            insertRestingOrder(order, asks_, orderLookup_);
        }
    }

    return executedTrades;
}

bool OrderBook::cancelOrder(OrderId orderId) {
    const auto lookupIt = orderLookup_.find(orderId);
    if (lookupIt == orderLookup_.end()) {
        return false;
    }

    const OrderLocation& loc = lookupIt->second;
    if (loc.side == Side::Buy) {
        eraseRestingOrder(bids_, loc.price, loc.iterator);
    } else {
        eraseRestingOrder(asks_, loc.price, loc.iterator);
    }

    orderLookup_.erase(lookupIt);
    return true;
}

std::vector<Trade> OrderBook::matchBuyOrder(Order& order) {
    return matchAgainstBook(
        order,
        asks_,
        [](Price bestAsk, Price limitPrice) { return bestAsk <= limitPrice; },
        orderLookup_,
        trades_);
}

std::vector<Trade> OrderBook::matchSellOrder(Order& order) {
    return matchAgainstBook(
        order,
        bids_,
        [](Price bestBid, Price limitPrice) { return bestBid >= limitPrice; },
        orderLookup_,
        trades_);
}

void OrderBook::exportTradesToCSV(const std::string& filename) const {
    std::ofstream out(filename);
    if (!out.is_open()) {
        throw std::runtime_error("Failed to open trade CSV file: " + filename);
    }

    out << "buy_order_id,sell_order_id,price,quantity\n";
    for (const auto& trade : trades_) {
        out << trade.buyOrderId << ","
            << trade.sellOrderId << ","
            << trade.price << ","
            << trade.quantity << "\n";
    }
}

void OrderBook::exportBookSnapshotToCSV(const std::string& filename) const {
    std::ofstream out(filename);
    if (!out.is_open()) {
        throw std::runtime_error("Failed to open book snapshot CSV file: " + filename);
    }

    out << "side,price,total_quantity,order_count\n";
    writeBookSideCSV(out, "Buy", bids_);
    writeBookSideCSV(out, "Sell", asks_);
}

} // namespace bidstack
