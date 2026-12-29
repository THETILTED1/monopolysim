#!/usr/bin/env python3
"""Runs every experiment, in passes, until the time is up.

    ./experiments.py [--hours 8] [--plan]

Each pass plays every cell once with fresh seeds. The first pass plays the cells that take a second
before the slow ones with real trading, and those one question at a time, so it can be stopped at any
moment; later passes only add precision, slow cells first. Results are appended to results/cells.csv as
they come, one line per cell and pass; run it again to carry on where it stopped.
"""

import argparse
import csv
import io
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).parent
BINARY = ROOT / "build" / "monopolysim"
RESULTS = ROOT / "results"
RAW = RESULTS / "raw"
CELLS = RESULTS / "cells.csv"
TUNED = RESULTS / "tuned.csv"
PLAYERS = range(2, 9)
PASSES = 4

# CPU seconds a game takes, by market and player count, measured on a 2020s desktop core.
COST = {"none": [.0001, .0003, .0004, .0005, .0006, .0007, .0008], "thumb": [.0001, .0003, .0004, .0005, .0006, .0008, .001],
        "sales": [.002, .8, 1.8, 4, 6, 8, 9], "swaps": [.002, 1, 2.7, 5.5, 9, 9, 9],
        "bundles": [.002, 1.5, 5, 12, 15, 17, 19], "threeway": [.002, 7, 16, 34, 60, 85, 107]}
CHEAP = ("none", "thumb")


def sh(*args):
    return subprocess.run([str(BINARY), *args], check=True, capture_output=True, text=True).stdout


def strategies():
    return [line.split(",")[0] for line in sh("strategies").splitlines()]


def tune():
    """The best policy hill climbing finds in each cheap world, for each number of players."""
    if TUNED.exists():
        with open(TUNED) as file:
            return {(r["market"], int(r["players"])): r["policy"] for r in csv.DictReader(file)}
    lines = ["market,players,steps,accepted,policy"]
    for market in CHEAP:
        for n in PLAYERS:
            lines.append(sh("tune", f"players={n}", f"market={market}", "steps=1500").strip())
            print("tuned", lines[-1], flush=True)
    TUNED.write_text("\n".join(lines) + "\n")
    return tune()


def plan(tuned):
    """Every cell of one pass, most important first: (experiment, games, options)."""
    cells = []

    def add(experiment, games, **options):
        cells.append((experiment, games, options))

    # How long do games last, and how do they end? One table of identical players per market.
    for n in PLAYERS:
        for market, games in [("none", 25000), ("thumb", 25000), ("swaps", 500), ("threeway", 60), ("bundles", 150),
                              ("sales", 150)]:
            add("lengths", games, players=n, market=market, limit=10000 if market in CHEAP else 2000)
        add("cornell", 25000, players=n, market="none", base="cornell", extra=0, auctions=0, limit=10000)

    # Does a strategy beat a table that buys everything? Half the seats play it, then a single one.
    for n in PLAYERS:
        for market in CHEAP:
            for name in [*strategies()[1:], "tuned-none", "tuned-thumb"]:
                rival = tuned[name[6:], n] if name.startswith("tuned-") else name
                add(f"half:{name}", 25000, players=n, market=market, rival=rival, limit=1000)
                add(f"lone:{name}", 25000, players=n, market=market, rival=rival, seats=1, limit=1000)

    # Which strategy, once everybody plays it, does not lose to a lone player trying another?
    field = ["buyall", "pawnall", "keep200", "keep500", "hot", "cheap", "sniper", "bid150", "tuned"]
    for n in PLAYERS:
        for market in CHEAP:
            policy = {name: tuned[market, n] if name == "tuned" else name for name in field}
            for base in field:
                for rival in field:
                    if base != rival:
                        add(f"invade:{base}<{rival}", 10000, players=n, market=market, base=policy[base],
                            rival=policy[rival], seats=1, limit=1000)

    # Is trading worth it to those who trade, and refusing to those who refuse?
    for n in PLAYERS[1:]:
        add("two-traders", 100, players=n, market="swaps", traders=2)
        if n > 3:
            add("one-holdout", 100, players=n, market="swaps", traders=n - 1)

    # What if a draw is worth nothing?
    for n in PLAYERS:
        add("win-only", 75, players=n, market="swaps", draw=0)

    # Does a strategy beat a table that buys everything when everybody trades?
    for name in ["tuned-thumb", "keep200", "keep500", "hot", "cheap", "nopawn", "four", "bid150"]:
        for n in PLAYERS:
            rival = tuned["thumb", n] if name == "tuned-thumb" else name
            add(f"half:{name}", 75, players=n, market="swaps", rival=rival)

    # Do the answers depend on how the trading is modelled?
    models = {"anticipate": {"anticipate": 1}, "heavy": {"confirm": 1600, "finalists": 12}, "fine-cash": {"steps": 12},
              "horizon-300": {"horizon": 300}, "horizon-1000": {"horizon": 1000}, "horizon-10000": {"horizon": 10000},
              "sigmas-1": {"sigmas": 1}, "sigmas-3": {"sigmas": 3}, "limit-10000": {"limit": 10000}}
    for n in (4, 6, 8):
        for label, options in models.items():
            if n < 8 or label in ("anticipate", "heavy", "fine-cash", "horizon-300"):
                add(f"robust:{label}", 50, players=n, market="swaps", **options)

    # What do the rules, printed and house, have to do with it?
    house = {"salary-0": {"salary": 0}, "salary-100": {"salary": 100}, "salary-300": {"salary": 300},
             "salary-400": {"salary": 400}, "cash-1000": {"cash": 1000}, "cash-2500": {"cash": 2500},
             "no-auctions": {"auctions": 0}, "jackpot": {"jackpot": 1}}
    for n in PLAYERS:
        for label, options in house.items():
            for market in CHEAP:
                add(f"house:{label}", 25000, players=n, market=market, **options)
            if n in (4, 6) and label in ("salary-100", "no-auctions", "jackpot"):
                add(f"house:{label}", 75, players=n, market="swaps", **options)
    return cells


def seconds(games, options, threads=14):
    cost = COST[options["market"]][options["players"] - 2] * games / threads
    extra = {"confirm": 4, "anticipate": 3, "steps": 2.5}
    for key, factor in extra.items():
        cost *= factor if key in options else 1
    return cost + 0.05


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--hours", type=float, default=8)
    parser.add_argument("--plan", action="store_true", help="print the expected cost and stop")
    args = parser.parse_args()

    if args.plan:
        fake = {(m, n): "buyall" for m in CHEAP for n in PLAYERS}
        cost = {}
        for experiment, games, options in plan(fake):
            key = experiment.split(":")[0] + " " + options["market"]
            count, total = cost.get(key, (0, 0))
            cost[key] = count + 1, total + seconds(games, options)
        for key, (count, total) in sorted(cost.items(), key=lambda kv: -kv[1][1]):
            print(f"{key:24s} {count:5d} cells {total / 60:7.1f} min a pass")
        print(f"{'all':24s} {sum(c for c, _ in cost.values()):5d} cells {sum(t for _, t in cost.values()) / 60:7.1f} min a pass, {PASSES} passes")
        return

    deadline = time.monotonic() + args.hours * 3600  # does not run while the computer sleeps
    RAW.mkdir(parents=True, exist_ok=True)
    cells = plan(tune())
    header = sh("header").strip()
    done = set()
    if CELLS.exists():
        with open(CELLS) as file:
            done = {(r["pass"], r["experiment"], r["players"], r["market"]) for r in csv.DictReader(file)}
    else:
        CELLS.write_text("pass,experiment," + header.split(",", 1)[1] + ",seconds\n")
    slowdown = 1.0  # how this machine compares with the cost table, learned as we go
    for number in range(1, PASSES + 1):
        skipped = 0
        for experiment, games, options in sorted(cells, key=lambda c: (c[2]["market"] in CHEAP) == (number > 1)):
            key = str(number), experiment, str(options["players"]), options["market"]
            if key in done:
                continue
            if time.monotonic() + slowdown * seconds(games, options) > deadline:
                skipped += 1  # something shorter may still fit
                continue
            keep = (experiment == "lengths" and (number == 1 or options["market"] not in CHEAP)) or experiment.startswith("robust")
            extra = [f"out={RAW / '-'.join([experiment.replace(':', '-'), options['market'], str(options['players']), str(number)])}"] if keep else []
            start = time.time()
            line = sh("play", f"games={games}", f"seed={number}", *[f"{k}={v}" for k, v in options.items()], *extra)
            took = time.time() - start
            if took > 5:
                slowdown = 0.9 * slowdown + 0.1 * took / seconds(games, options)
            with open(CELLS, "a") as file:
                file.write(f"{number},{experiment}," + line.strip().split(",", 1)[1] + f",{took:.1f}\n")
            if options["market"] not in CHEAP:
                row = next(csv.DictReader(io.StringIO(header + "\n" + line)))
                print(f"{time.strftime('%H:%M')} pass {number} {experiment:22s} {options['market']:8s} n={options['players']} "
                      f"draws {float(row['draws']):.3f} share {float(row['watched_share']):.3f} ({took:.0f}s, x{slowdown:.2f})", flush=True)
        print(f"{time.strftime('%H:%M')} pass {number} {f'out of time, {skipped} cells left' if skipped else 'complete'}", flush=True)


if __name__ == "__main__":
    main()
