import atexit
import json
import subprocess
import threading
from pathlib import Path

from flask import Flask, jsonify, render_template, request

ROOT_DIR = Path(__file__).resolve().parent.parent
CLI_PATH = ROOT_DIR / "bidstack_cli.exe"

SEED_ORDERS = [
    "ADD BUY LIMIT 9995 45",
    "ADD BUY LIMIT 9990 80",
    "ADD BUY LIMIT 9985 120",
    "ADD BUY LIMIT 9980 65",
    "ADD SELL LIMIT 10005 40",
    "ADD SELL LIMIT 10010 75",
    "ADD SELL LIMIT 10015 110",
    "ADD SELL LIMIT 10020 90",
]

app = Flask(__name__, template_folder="templates")

_lock = threading.Lock()
_proc = None
_seeded = False


def _shutdown_process():
    global _proc
    if _proc is not None and _proc.poll() is None:
        try:
            _proc.terminate()
            _proc.wait(timeout=2)
        except Exception:
            _proc.kill()
    _proc = None


atexit.register(_shutdown_process)


def _send_raw_locked(command: str) -> dict:
    assert _proc is not None and _proc.stdin is not None and _proc.stdout is not None
    _proc.stdin.write(command + "\n")
    _proc.stdin.flush()
    response_line = _proc.stdout.readline()
    if not response_line:
        raise RuntimeError("bidstack_cli.exe terminated unexpectedly")
    return json.loads(response_line)


def _reset_and_seed_locked() -> dict:
    state = _send_raw_locked("RESET")
    for cmd in SEED_ORDERS:
        state = _send_raw_locked(cmd)
    return state


def _ensure_process_locked():
    global _proc, _seeded
    if _proc is None or _proc.poll() is not None:
        if not CLI_PATH.exists():
            raise FileNotFoundError(
                f"Compiled bridge not found at {CLI_PATH}. "
                "Build it with: g++ -O3 -std=c++17 -Wall -Wextra -Iinclude src/OrderBook.cpp src/server_cli.cpp -o bidstack_cli.exe"
            )
        _proc = subprocess.Popen(
            [str(CLI_PATH)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            bufsize=1,
            cwd=str(ROOT_DIR),
        )
        _seeded = False

    if not _seeded:
        _reset_and_seed_locked()
        _seeded = True


def _run_command(command: str) -> dict:
    with _lock:
        _ensure_process_locked()
        return _send_raw_locked(command)


@app.get("/")
def index():
    return render_template("index.html")


@app.get("/api/state")
def get_state():
    try:
        state = _run_command("STATE")
        return jsonify(state)
    except Exception as exc:
        return jsonify({"ok": False, "error": str(exc)}), 500


@app.post("/api/order")
def place_order():
    payload = request.get_json(silent=True) or {}
    side = str(payload.get("side", "")).strip().upper()
    order_type = str(payload.get("type", "")).strip().upper()

    if side not in ("BUY", "SELL"):
        return jsonify({"ok": False, "error": "Side must be BUY or SELL"}), 400
    if order_type not in ("LIMIT", "MARKET"):
        return jsonify({"ok": False, "error": "Type must be LIMIT or MARKET"}), 400

    try:
        qty = int(payload.get("qty", 0))
    except (TypeError, ValueError):
        return jsonify({"ok": False, "error": "Quantity must be a positive integer"}), 400

    if qty <= 0:
        return jsonify({"ok": False, "error": "Quantity must be greater than zero"}), 400

    if order_type == "LIMIT":
        if "priceTicks" in payload and payload["priceTicks"] is not None:
            try:
                price_ticks = int(payload["priceTicks"])
            except (TypeError, ValueError):
                return jsonify({"ok": False, "error": "Invalid price ticks"}), 400
        else:
            try:
                price_dollars = float(payload.get("price", 0))
            except (TypeError, ValueError):
                return jsonify({"ok": False, "error": "Invalid price"}), 400
            price_ticks = int(round(price_dollars * 100))

        if price_ticks <= 0:
            return jsonify({"ok": False, "error": "Limit price must be greater than zero"}), 400
    else:
        price_ticks = 0

    try:
        state = _run_command(f"ADD {side} {order_type} {price_ticks} {qty}")
        status = 200 if state.get("ok", False) else 400
        return jsonify(state), status
    except Exception as exc:
        return jsonify({"ok": False, "error": str(exc)}), 500


@app.post("/api/cancel/<int:order_id>")
def cancel_order(order_id: int):
    if order_id <= 0:
        return jsonify({"ok": False, "error": "Invalid order ID"}), 400
    try:
        state = _run_command(f"CANCEL {order_id}")
        status = 200 if state.get("ok", False) else 404
        return jsonify(state), status
    except Exception as exc:
        return jsonify({"ok": False, "error": str(exc)}), 500


@app.post("/api/reset")
def reset_book():
    try:
        with _lock:
            _ensure_process_locked()
            state = _reset_and_seed_locked()
        return jsonify(state)
    except Exception as exc:
        return jsonify({"ok": False, "error": str(exc)}), 500


if __name__ == "__main__":
    with _lock:
        _ensure_process_locked()
    app.run(host="127.0.0.1", port=5000, debug=False, use_reloader=False)
