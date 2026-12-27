#include "OrderBook.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::string trimCR(std::string line) {
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return line;
}

std::string toUpper(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return s;
}

std::string escapeJson(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (char ch : input) {
        switch (ch) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:   out += ch; break;
        }
    }
    return out;
}

template <typename BookMap>
void serializeBookSide(std::ostringstream& os, const BookMap& book) {
    os << "[";
    bool firstLevel = true;
    for (const auto& [price, orders] : book) {
        if (!firstLevel) {
            os << ",";
        }
        firstLevel = false;

        std::uint64_t totalQty = 0;
        for (const auto& order : orders) {
            totalQty += order.remainingQuantity;
        }

        os << "{\"price\":" << price
           << ",\"totalQty\":" << totalQty
           << ",\"orders\":[";
        bool firstOrder = true;
        for (const auto& order : orders) {
            if (!firstOrder) {
                os << ",";
            }
            firstOrder = false;
            os << "{\"id\":" << order.id
               << ",\"qty\":" << order.remainingQuantity << "}";
        }
        os << "]}";
    }
    os << "]";
}

std::string serializeState(
    const bidstack::OrderBook& book,
    bool ok,
    const std::string& errorMsg = "",
    const std::vector<bidstack::Trade>* lastTrades = nullptr) {
    std::ostringstream os;
    os << "{\"ok\":" << (ok ? "true" : "false");

    if (!errorMsg.empty()) {
        os << ",\"error\":\"" << escapeJson(errorMsg) << "\"";
    }

    os << ",\"bids\":";
    serializeBookSide(os, book.getBids());

    os << ",\"asks\":";
    serializeBookSide(os, book.getAsks());

    const auto& allTrades = book.getTrades();
    constexpr std::size_t kMaxTrades = 25;
    const std::size_t startIdx = (allTrades.size() > kMaxTrades) ? (allTrades.size() - kMaxTrades) : 0;

    os << ",\"trades\":[";
    for (std::size_t i = startIdx; i < allTrades.size(); ++i) {
        if (i > startIdx) {
            os << ",";
        }
        const auto& t = allTrades[i];
        os << "{\"buyOrderId\":" << t.buyOrderId
           << ",\"sellOrderId\":" << t.sellOrderId
           << ",\"price\":" << t.price
           << ",\"quantity\":" << t.quantity << "}";
    }
    os << "]";

    if (lastTrades != nullptr) {
        os << ",\"executedCount\":" << lastTrades->size();
    }

    const auto& bids = book.getBids();
    const auto& asks = book.getAsks();

    if (bids.empty()) {
        os << ",\"bestBid\":null";
    } else {
        os << ",\"bestBid\":" << bids.begin()->first;
    }

    if (asks.empty()) {
        os << ",\"bestAsk\":null";
    } else {
        os << ",\"bestAsk\":" << asks.begin()->first;
    }

    if (bids.empty() || asks.empty()) {
        os << ",\"spread\":null";
    } else {
        os << ",\"spread\":" << (asks.begin()->first - bids.begin()->first);
    }

    os << ",\"orderCount\":" << book.getOrderCount() << "}";
    return os.str();
}

} // namespace

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    bidstack::OrderBook book;
    bidstack::OrderId nextOrderId = 1;

    std::string line;
    while (std::getline(std::cin, line)) {
        line = trimCR(line);
        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) {
            continue;
        }
        cmd = toUpper(cmd);

        if (cmd == "STATE") {
            std::cout << serializeState(book, true) << "\n" << std::flush;
        } else if (cmd == "RESET") {
            book = bidstack::OrderBook();
            nextOrderId = 1;
            std::cout << serializeState(book, true) << "\n" << std::flush;
        } else if (cmd == "CANCEL") {
            bidstack::OrderId orderId = 0;
            if (!(iss >> orderId) || orderId == 0) {
                std::cout << serializeState(book, false, "Invalid order ID") << "\n" << std::flush;
                continue;
            }
            const bool removed = book.cancelOrder(orderId);
            if (!removed) {
                std::cout << serializeState(book, false, "Order ID not found") << "\n" << std::flush;
            } else {
                std::cout << serializeState(book, true) << "\n" << std::flush;
            }
        } else if (cmd == "ADD") {
            std::string sideStr;
            std::string typeStr;
            long long priceTicks = 0;
            long long qtyVal = 0;

            if (!(iss >> sideStr >> typeStr >> priceTicks >> qtyVal)) {
                std::cout << serializeState(book, false, "Invalid ADD syntax") << "\n" << std::flush;
                continue;
            }

            sideStr = toUpper(sideStr);
            typeStr = toUpper(typeStr);

            bidstack::Side side;
            if (sideStr == "BUY") {
                side = bidstack::Side::Buy;
            } else if (sideStr == "SELL") {
                side = bidstack::Side::Sell;
            } else {
                std::cout << serializeState(book, false, "Invalid side") << "\n" << std::flush;
                continue;
            }

            bidstack::OrderType orderType;
            if (typeStr == "LIMIT") {
                orderType = bidstack::OrderType::Limit;
            } else if (typeStr == "MARKET") {
                orderType = bidstack::OrderType::Market;
            } else {
                std::cout << serializeState(book, false, "Invalid order type") << "\n" << std::flush;
                continue;
            }

            if (qtyVal <= 0 || qtyVal > 1000000000LL) {
                std::cout << serializeState(book, false, "Quantity must be positive") << "\n" << std::flush;
                continue;
            }
            if (orderType == bidstack::OrderType::Limit && priceTicks <= 0) {
                std::cout << serializeState(book, false, "Limit price must be positive") << "\n" << std::flush;
                continue;
            }

            try {
                bidstack::Order order(
                    nextOrderId++,
                    side,
                    orderType,
                    static_cast<bidstack::Price>(priceTicks),
                    static_cast<bidstack::Quantity>(qtyVal));
                auto trades = book.addOrder(order);
                std::cout << serializeState(book, true, "", &trades) << "\n" << std::flush;
            } catch (const std::exception& ex) {
                std::cout << serializeState(book, false, ex.what()) << "\n" << std::flush;
            }
        } else {
            std::cout << serializeState(book, false, "Unknown command") << "\n" << std::flush;
        }
    }

    return 0;
}
