#include "OrderBook.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

namespace {

enum class OpType {
    Limit,
    Market,
    Cancel
};

struct SimOp {
    OpType type;
    bidstack::Order order;
    std::size_t cancelRoll;
};

} // namespace

int main() {
    constexpr std::size_t kTotalOperations = 100000;
    constexpr std::uint32_t kSeed = 42;

    std::mt19937 rng(kSeed);
    std::uniform_int_distribution<int> opDist(0, 99);       // 0-79 Limit, 80-89 Market, 90-99 Cancel
    std::uniform_int_distribution<int> sideDist(0, 1);
    std::uniform_int_distribution<int> offsetDist(-50, 50);
    std::uniform_int_distribution<int> driftStepDist(0, 9); // 20% chance to drift mid-price by +-1
    std::uniform_int_distribution<bidstack::Quantity> qtyDist(1, 100);
    std::uniform_int_distribution<std::size_t> cancelRollDist(0, kTotalOperations * 10);

    std::vector<SimOp> ops;
    ops.reserve(kTotalOperations);

    bidstack::Price midPrice = 10000;
    bidstack::OrderId nextOrderId = 1;
    std::size_t limitCount = 0;
    std::size_t marketCount = 0;
    std::size_t cancelCount = 0;

    for (std::size_t i = 0; i < kTotalOperations; ++i) {
        const int opRoll = opDist(rng);

        // Slowly drift mid-price around 10000
        const int driftRoll = driftStepDist(rng);
        if (driftRoll == 0) {
            midPrice += 1;
        } else if (driftRoll == 1 && midPrice > 100) {
            midPrice -= 1;
        }

        if (opRoll < 80 || limitCount == 0) {
            const auto side = (sideDist(rng) == 0) ? bidstack::Side::Buy : bidstack::Side::Sell;
            const bidstack::Price price = std::max<bidstack::Price>(1, midPrice + offsetDist(rng));
            const bidstack::Quantity qty = qtyDist(rng);
            ops.push_back({
                OpType::Limit,
                bidstack::Order(nextOrderId++, side, bidstack::OrderType::Limit, price, qty),
                0
            });
            ++limitCount;
        } else if (opRoll < 90) {
            const auto side = (sideDist(rng) == 0) ? bidstack::Side::Buy : bidstack::Side::Sell;
            const bidstack::Quantity qty = qtyDist(rng);
            ops.push_back({
                OpType::Market,
                bidstack::Order(nextOrderId++, side, bidstack::OrderType::Market, 0, qty),
                0
            });
            ++marketCount;
        } else {
            ops.push_back({
                OpType::Cancel,
                bidstack::Order(0, bidstack::Side::Buy, bidstack::OrderType::Limit, 0, 0),
                cancelRollDist(rng)
            });
            ++cancelCount;
        }
    }

    bidstack::OrderBook book;
    std::vector<bidstack::OrderId> activeCandidateIds;
    activeCandidateIds.reserve(limitCount);

    std::size_t successfulCancels = 0;

    // Time ONLY the matching and cancellation loop
    const auto start = std::chrono::steady_clock::now();

    for (const auto& op : ops) {
        if (op.type == OpType::Limit) {
            book.addOrder(op.order);
            activeCandidateIds.push_back(op.order.id);
        } else if (op.type == OpType::Market) {
            book.addOrder(op.order);
        } else {
            if (!activeCandidateIds.empty()) {
                const std::size_t idx = op.cancelRoll % activeCandidateIds.size();
                if (book.cancelOrder(activeCandidateIds[idx])) {
                    ++successfulCancels;
                }
                activeCandidateIds[idx] = activeCandidateIds.back();
                activeCandidateIds.pop_back();
            }
        }
    }

    const auto end = std::chrono::steady_clock::now();

    const std::chrono::duration<double, std::milli> elapsedMs = end - start;
    const double elapsedSeconds = elapsedMs.count() / 1000.0;
    const double throughput = static_cast<double>(kTotalOperations) / elapsedSeconds;
    const double avgLatencyUs = (elapsedMs.count() * 1000.0) / static_cast<double>(kTotalOperations);

    std::cout << std::fixed << std::setprecision(3);
    std::cout << "=== BidStack 100k OrderBook Benchmark ===\n";
    std::cout << "Total Orders: " << kTotalOperations
              << " (Limit: " << limitCount
              << ", Market: " << marketCount
              << ", Cancels: " << cancelCount
              << ", Successful Cancels: " << successfulCancels << ")\n";
    std::cout << "Trades Executed: " << book.getTrades().size() << "\n";
    std::cout << "Active Resting Orders: " << book.getOrderCount() << "\n";
    std::cout << "Total Elapsed Time (ms): " << elapsedMs.count() << "\n";
    std::cout << std::setprecision(0);
    std::cout << "Throughput (orders/sec): " << throughput << "\n";
    std::cout << std::setprecision(4);
    std::cout << "Average Latency (microseconds/order): " << avgLatencyUs << "\n";

    book.exportTradesToCSV("data/trades.csv");
    book.exportBookSnapshotToCSV("data/book_snapshot.csv");

    return 0;
}
