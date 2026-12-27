#include "OrderBook.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace bidstack {

std::vector<Trade> OrderBook::addOrder(Order order) {
    if (order.remainingQuantity == 0) {
        return {};
    }

    // Reject duplicate active order IDs
    if (orderLookup_.find(order.id) != orderLookup_.end()) {
        throw std::invalid_argument("Duplicate OrderId in OrderBook");
    }

    std::vector<Trade> executedTrades = (order.side == Side::Buy)
        ? matchBuyOrder(order)
        : matchSellOrder(order);

    // Rest unfilled Limit orders on the book (unfilled Market orders are dropped)
    if (!order.isFilled() && order.type == OrderType::Limit) {
        if (order.side == Side::Buy) {
            auto& level = bids_[order.price];
            level.push_back(order);
            orderLookup_[order.id] = {Side::Buy, order.price, std::prev(level.end())};
        } else {
            auto& level = asks_[order.price];
            level.push_back(order);
            orderLookup_[order.id] = {Side::Sell, order.price, std::prev(level.end())};
        }
    }

    trades_.insert(trades_.end(), executedTrades.begin(), executedTrades.end());
    return executedTrades;
}

std::vector<Trade> OrderBook::matchBuyOrder(Order& order) {
    std::vector<Trade> executedTrades;

    while (!order.isFilled() && !asks_.empty()) {
        auto bestAskIt = asks_.begin();
        Price bestAskPrice = bestAskIt->first;

        // Limit buy cannot cross a higher ask
        if (order.type == OrderType::Limit && order.price < bestAskPrice) {
            break;
        }

        auto& levelOrders = bestAskIt->second;
        Order& restingOrder = levelOrders.front();

        Quantity fillQty = std::min(order.remainingQuantity, restingOrder.remainingQuantity);
        order.fill(fillQty);
        restingOrder.fill(fillQty);

        executedTrades.push_back(Trade{
            order.id,
            restingOrder.id,
            restingOrder.price,
            fillQty
        });

        if (restingOrder.isFilled()) {
            orderLookup_.erase(restingOrder.id);
            levelOrders.pop_front();
        }

        if (levelOrders.empty()) {
            asks_.erase(bestAskIt);
        }
    }

    return executedTrades;
}

std::vector<Trade> OrderBook::matchSellOrder(Order& order) {
    std::vector<Trade> executedTrades;

    while (!order.isFilled() && !bids_.empty()) {
        auto bestBidIt = bids_.begin();
        Price bestBidPrice = bestBidIt->first;

        // Limit sell cannot cross a lower bid
        if (order.type == OrderType::Limit && order.price > bestBidPrice) {
            break;
        }

        auto& levelOrders = bestBidIt->second;
        Order& restingOrder = levelOrders.front();

        Quantity fillQty = std::min(order.remainingQuantity, restingOrder.remainingQuantity);
        order.fill(fillQty);
        restingOrder.fill(fillQty);

        executedTrades.push_back(Trade{
            restingOrder.id,
            order.id,
            restingOrder.price,
            fillQty
        });

        if (restingOrder.isFilled()) {
            orderLookup_.erase(restingOrder.id);
            levelOrders.pop_front();
        }

        if (levelOrders.empty()) {
            bids_.erase(bestBidIt);
        }
    }

    return executedTrades;
}

bool OrderBook::cancelOrder(OrderId orderId) {
    auto lookupIt = orderLookup_.find(orderId);
    if (lookupIt == orderLookup_.end()) {
        return false;
    }

    const auto& loc = lookupIt->second;

    if (loc.side == Side::Buy) {
        auto levelIt = bids_.find(loc.price);
        if (levelIt != bids_.end()) {
            levelIt->second.erase(loc.iterator);
            if (levelIt->second.empty()) {
                bids_.erase(levelIt);
            }
        }
    } else {
        auto levelIt = asks_.find(loc.price);
        if (levelIt != asks_.end()) {
            levelIt->second.erase(loc.iterator);
            if (levelIt->second.empty()) {
                asks_.erase(levelIt);
            }
        }
    }

    orderLookup_.erase(lookupIt);
    return true;
}

void OrderBook::exportTradesToCSV(const std::string& filename) const {
    std::ofstream out(filename);
    if (!out.is_open()) {
        throw std::runtime_error("Failed to open file for writing: " + filename);
    }

    out << "buy_order_id,sell_order_id,price,quantity\n";
    for (const auto& t : trades_) {
        out << t.buyOrderId << ','
            << t.sellOrderId << ','
            << t.price << ','
            << t.quantity << '\n';
    }
}

void OrderBook::exportBookSnapshotToCSV(const std::string& filename) const {
    std::ofstream out(filename);
    if (!out.is_open()) {
        throw std::runtime_error("Failed to open file for writing: " + filename);
    }

    out << "side,price,quantity\n";

    for (const auto& [price, orders] : bids_) {
        Quantity totalQty = 0;
        for (const auto& o : orders) {
            totalQty += o.remainingQuantity;
        }
        out << "BUY," << price << ',' << totalQty << '\n';
    }

    for (const auto& [price, orders] : asks_) {
        Quantity totalQty = 0;
        for (const auto& o : orders) {
            totalQty += o.remainingQuantity;
        }
        out << "SELL," << price << ',' << totalQty << '\n';
    }
}

} // namespace bidstack