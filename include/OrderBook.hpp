#pragma once

#include "Order.hpp"
#include "Trade.hpp"

#include <cstddef>
#include <functional>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace bidstack {

class OrderBook {
public:
    // Adds an order, matches against the opposite side, and rests any unfilled limit remainder.
    std::vector<Trade> addOrder(Order order);

    // Cancels a resting order by ID in O(1) average time.
    bool cancelOrder(OrderId orderId);

    std::size_t getOrderCount() const { return orderLookup_.size(); }
    const std::vector<Trade>& getTrades() const { return trades_; }
    const std::map<Price, std::list<Order>, std::greater<Price>>& getBids() const { return bids_; }
    const std::map<Price, std::list<Order>>& getAsks() const { return asks_; }

    void exportTradesToCSV(const std::string& filename) const;
    void exportBookSnapshotToCSV(const std::string& filename) const;

private:
    struct OrderLocation {
        Side side;
        Price price;
        std::list<Order>::iterator iterator;
    };

    std::map<Price, std::list<Order>, std::greater<Price>> bids_;
    std::map<Price, std::list<Order>> asks_;
    std::unordered_map<OrderId, OrderLocation> orderLookup_;
    std::vector<Trade> trades_;

    std::vector<Trade> matchBuyOrder(Order& order);
    std::vector<Trade> matchSellOrder(Order& order);
};

} // namespace bidstack
