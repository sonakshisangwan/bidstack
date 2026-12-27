# BidStack — Low-Latency Limit Order Book & Matching Engine

**BidStack** is a C++17 price-time priority (FIFO) limit order book and matching engine built for deterministic, low-latency order execution and $O(1)$ cancellations. It is paired with a 100,000-order synthetic market simulator and a Python analytics pipeline that visualizes simulated execution prices, trade volume, and resting market depth.

## Market Visualizations

![Order Book Market Depth](assets/order_book_depth.png)

![Simulated Execution Price & Volume](assets/price_volume.png)

## Key Features

- **Price-Time Priority (FIFO):** Matches incoming orders against the best opposing price level first, breaking ties strictly by arrival order.
- **Limit & Market Orders:** Supports resting limit orders and immediate market-order sweeps across multiple price levels without resting unfilled market remainders.
- **Partial Fills:** Cleanly decrements remaining quantities across multi-order and multi-level matches while keeping unfilled limit remainders active on the book.
- **$O(1)$ Average-Time Cancellation:** Cancels resting orders directly via stored list iterators without scanning price levels.
- **Integer-Tick Pricing:** Represents prices as signed 64-bit integers (`int64_t` ticks/cents, e.g., `$100.50 -> 10050`) to eliminate floating-point rounding errors.
- **CSV Export Pipeline:** Exports complete trade history (`data/trades.csv`) and aggregated order-book depth snapshots (`data/book_snapshot.csv`) for downstream visualization.

## Architecture & Data Structures

```text
bidstack::OrderBook
├── bids_        : std::map<Price, std::list<Order>, std::greater<Price>>   // Sorted descending (best bid at begin())
├── asks_        : std::map<Price, std::list<Order>>                        // Sorted ascending  (best ask at begin())
├── orderLookup_ : std::unordered_map<OrderId, OrderLocation>               // O(1) lookup -> {side, price, list::iterator}
└── trades_      : std::vector<Trade>                                       // Chronological execution tape
```

- **`std::map<Price, std::list<Order>>` (and `std::greater<Price>` for bids):** Keeps active price levels ordered so best bid and best ask sit at `.begin()`, with $O(\log P)$ price-level lookup and empty-level cleanup.
- **`std::list<Order>` per price level:** Preserves FIFO arrival order with $O(1)$ push/pop and **iterator stability** across insertions and cancellations at the same price.
- **`std::unordered_map<OrderId, OrderLocation>`:** Maps each active `OrderId` to its `{side, price, std::list<Order>::iterator}` tuple, enabling $O(1)$ average-time order cancellation and duplicate-ID rejection.

## Benchmark Results

Measured over **100,000** pre-generated synthetic market operations (`std::mt19937(42)` with a drifting mid-price starting at `10000 ± 50`), timing strictly the matching and cancellation loop using `std::chrono::steady_clock` (`g++ -O3 -std=c++17`):

| Metric | Value |
| --- | --- |
| **Total Operations** | 100,000 (80,018 Limit, 9,978 Market, 10,004 Cancels) |
| **Trades Executed** | 81,540 |
| **Active Resting Orders** | 6,507 |
| **Total Elapsed Time** | 30.399 ms |
| **Throughput** | 3,289,625 orders/sec |
| **Average Latency** | 0.3040 µs/order |

## Build, Test & Visualize

Run the following commands in PowerShell from the repository root:

### 1. Compile & Run Unit Tests
```powershell
g++ -std=c++17 -Wall -Wextra -Iinclude src/OrderBook.cpp tests/test_orderbook.cpp -o run_tests.exe
.\run_tests.exe
```

### 2. Compile & Run the `-O3` 100k-Order Benchmark
```powershell
g++ -O3 -std=c++17 -Wall -Wextra -Iinclude src/OrderBook.cpp src/main.cpp -o bidstack.exe
.\bidstack.exe
```

### 3. Generate Market Charts
Requires Python 3 with `numpy` and `matplotlib` (`pip install numpy matplotlib` if not already installed):
```powershell
python visualizer/plot_market.py
```

## Interactive Web UI

![Interactive Web UI](assets/web_ui.png)

Launch the pastel minimalist trading terminal backed directly by the compiled C++17 `OrderBook` engine (`bidstack_cli.exe`):

```powershell
# 1. Build the C++ JSON-lines bridge
g++ -O3 -std=c++17 -Wall -Wextra -Iinclude src/OrderBook.cpp src/server_cli.cpp -o bidstack_cli.exe

# 2. Start the Flask web server (install Flask first if needed: pip install flask)
python web/app.py
```

Then open `http://127.0.0.1:5000` in your browser to submit Limit/Market orders, cancel resting orders in $O(1)$, and watch live executions.

