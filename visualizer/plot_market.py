import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter
import numpy as np


def load_trades(csv_path: Path):
    prices = []
    quantities = []
    with csv_path.open("r", newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for row in reader:
            prices.append(float(row["price"]) / 100.0)
            quantities.append(int(row["quantity"]))
    return np.asarray(prices, dtype=np.float64), np.asarray(quantities, dtype=np.int64)


def load_book_snapshot(csv_path: Path):
    bids = []
    asks = []
    with csv_path.open("r", newline="", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        for row in reader:
            side = row["side"].strip().upper()
            price_dollars = float(row["price"]) / 100.0
            qty = int(row["total_quantity"])
            if side == "BUY":
                bids.append((price_dollars, qty))
            elif side == "SELL":
                asks.append((price_dollars, qty))

    # Sort Bids descending and Asks ascending before computing cumulative depth
    bids.sort(key=lambda x: x[0], reverse=True)
    asks.sort(key=lambda x: x[0])

    bid_prices = np.asarray([p for p, _ in bids], dtype=np.float64)
    bid_cum_vol = np.cumsum([q for _, q in bids], dtype=np.int64) if bids else np.array([], dtype=np.int64)

    ask_prices = np.asarray([p for p, _ in asks], dtype=np.float64)
    ask_cum_vol = np.cumsum([q for _, q in asks], dtype=np.int64) if asks else np.array([], dtype=np.int64)

    return bid_prices, bid_cum_vol, ask_prices, ask_cum_vol


def plot_price_volume(prices: np.ndarray, quantities: np.ndarray, out_path: Path):
    if prices.size == 0:
        raise ValueError("No trades found in trades.csv")

    trade_indices = np.arange(1, prices.size + 1)

    fig, (ax_price, ax_vol) = plt.subplots(
        2,
        1,
        figsize=(12, 7.5),
        sharex=True,
        gridspec_kw={"height_ratios": [2.2, 1.0], "hspace": 0.12},
    )

    # Top subplot: execution price and 50-trade moving average
    ax_price.plot(
        trade_indices,
        prices,
        color="#1f77b4",
        linewidth=0.8,
        alpha=0.65,
        label="Execution Price",
    )

    window = 50
    if prices.size >= window:
        ma = np.convolve(prices, np.ones(window, dtype=np.float64) / window, mode="valid")
        ax_price.plot(
            trade_indices[window - 1 :],
            ma,
            color="#d62728",
            linewidth=1.5,
            label=f"{window}-Trade Moving Average",
        )

    ax_price.set_title("BidStack — Simulated Execution Price & Volume", fontsize=14, fontweight="bold", pad=12)
    ax_price.set_ylabel("Execution Price ($)", fontsize=11)
    ax_price.yaxis.set_major_formatter(FuncFormatter(lambda x, _: f"${x:.2f}"))
    ax_price.grid(True, linestyle="--", alpha=0.35)
    ax_price.legend(loc="upper left", frameon=True, framealpha=0.9)

    # Bottom subplot: trade volume bar chart
    ax_vol.bar(
        trade_indices,
        quantities,
        width=1.0,
        color="#2ca02c",
        alpha=0.65,
        linewidth=0,
        label="Trade Volume",
    )
    ax_vol.set_xlabel("Trade Index", fontsize=11)
    ax_vol.set_ylabel("Volume (Qty)", fontsize=11)
    ax_vol.set_xlim(1, prices.size)
    ax_vol.grid(True, linestyle="--", alpha=0.35)
    ax_vol.legend(loc="upper right", frameon=True, framealpha=0.9)

    fig.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)


def plot_order_book_depth(
    bid_prices: np.ndarray,
    bid_cum_vol: np.ndarray,
    ask_prices: np.ndarray,
    ask_cum_vol: np.ndarray,
    out_path: Path,
):
    if bid_prices.size == 0 and ask_prices.size == 0:
        raise ValueError("No resting orders found in book_snapshot.csv")

    fig, ax = plt.subplots(figsize=(12, 6.5))

    if bid_prices.size > 0:
        ax.step(bid_prices, bid_cum_vol, where="post", color="#1b7837", linewidth=2.0, label="Bids (Cumulative Buy Depth)")
        ax.fill_between(bid_prices, bid_cum_vol, step="post", color="#5aae61", alpha=0.30)

    if ask_prices.size > 0:
        ax.step(ask_prices, ask_cum_vol, where="post", color="#c62828", linewidth=2.0, label="Asks (Cumulative Sell Depth)")
        ax.fill_between(ask_prices, ask_cum_vol, step="post", color="#ef5350", alpha=0.28)

    max_depth = max(
        int(bid_cum_vol[-1]) if bid_cum_vol.size > 0 else 0,
        int(ask_cum_vol[-1]) if ask_cum_vol.size > 0 else 0,
    )

    if bid_prices.size > 0 and ask_prices.size > 0:
        best_bid = bid_prices[0]
        best_ask = ask_prices[0]
        spread_dollars = best_ask - best_bid
        spread_ticks = int(round(spread_dollars * 100))
        mid_price = (best_bid + best_ask) / 2.0

        ax.axvline(best_bid, color="#1b7837", linestyle="--", linewidth=1.2, alpha=0.8)
        ax.axvline(best_ask, color="#c62828", linestyle="--", linewidth=1.2, alpha=0.8)
        ax.axvspan(best_bid, best_ask, color="#ffd92f", alpha=0.18, label="Bid-Ask Spread")

        ax.annotate(
            f"Best Bid: ${best_bid:.2f}",
            xy=(best_bid, bid_cum_vol[0]),
            xytext=(-18, 55),
            textcoords="offset points",
            ha="right",
            fontsize=9.5,
            fontweight="bold",
            color="#1b7837",
            bbox=dict(boxstyle="round,pad=0.3", facecolor="white", edgecolor="#1b7837", alpha=0.9),
            arrowprops=dict(arrowstyle="->", color="#1b7837", lw=1.0),
        )

        ax.annotate(
            f"Best Ask: ${best_ask:.2f}",
            xy=(best_ask, ask_cum_vol[0]),
            xytext=(18, 55),
            textcoords="offset points",
            ha="left",
            fontsize=9.5,
            fontweight="bold",
            color="#c62828",
            bbox=dict(boxstyle="round,pad=0.3", facecolor="white", edgecolor="#c62828", alpha=0.9),
            arrowprops=dict(arrowstyle="->", color="#c62828", lw=1.0),
        )

        ax.annotate(
            f"Spread: ${spread_dollars:.2f}\n({spread_ticks} ticks)",
            xy=(mid_price, max_depth * 0.85),
            ha="center",
            va="top",
            fontsize=10,
            fontweight="bold",
            color="#333333",
            bbox=dict(boxstyle="round,pad=0.4", facecolor="#fff8dc", edgecolor="#999999", alpha=0.95),
        )

    ax.set_title("BidStack — Order Book Market Depth", fontsize=14, fontweight="bold", pad=12)
    ax.set_xlabel("Price ($)", fontsize=11)
    ax.set_ylabel("Cumulative Resting Quantity", fontsize=11)
    ax.xaxis.set_major_formatter(FuncFormatter(lambda x, _: f"${x:.2f}"))
    ax.set_ylim(bottom=0)
    ax.grid(True, linestyle="--", alpha=0.35)
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.11), ncol=3, frameon=True, framealpha=0.9)

    fig.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)


def main():
    root_dir = Path(__file__).resolve().parent.parent
    data_dir = root_dir / "data"
    assets_dir = root_dir / "assets"
    assets_dir.mkdir(parents=True, exist_ok=True)

    trades_csv = data_dir / "trades.csv"
    snapshot_csv = data_dir / "book_snapshot.csv"

    prices, quantities = load_trades(trades_csv)
    bid_prices, bid_cum_vol, ask_prices, ask_cum_vol = load_book_snapshot(snapshot_csv)

    price_volume_out = assets_dir / "price_volume.png"
    depth_out = assets_dir / "order_book_depth.png"

    plot_price_volume(prices, quantities, price_volume_out)
    plot_order_book_depth(bid_prices, bid_cum_vol, ask_prices, ask_cum_vol, depth_out)

    print(f"Generated {price_volume_out} ({prices.size} trades)")
    print(f"Generated {depth_out} ({bid_prices.size} bid levels, {ask_prices.size} ask levels)")


if __name__ == "__main__":
    main()
