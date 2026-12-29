#!/usr/bin/env python3
"""Turns results/cells.csv and results/raw into results/summary.md. Standard library only."""

import csv
import math
from collections import Counter, defaultdict
from pathlib import Path

RESULTS = Path(__file__).parent / "results"
RAW = RESULTS / "raw"
PLAYERS = range(2, 9)
MARKETS = ["none", "thumb", "sales", "swaps", "bundles", "threeway"]
GROUPS = ["brown", "light blue", "pink", "orange", "red", "yellow", "green", "dark blue", "railroads", "utilities"]
GROUP_OF = {1: 0, 3: 0, 6: 1, 8: 1, 9: 1, 11: 2, 13: 2, 14: 2, 16: 3, 18: 3, 19: 3, 21: 4, 23: 4, 24: 4, 26: 5, 27: 5,
            29: 5, 31: 6, 32: 6, 34: 6, 37: 7, 39: 7, 5: 8, 15: 8, 25: 8, 35: 8, 12: 9, 28: 9}


def cells():
    """Every cell with its passes pooled: means weighted by games, errors combined to match."""
    pooled = {}
    with open(RESULTS / "cells.csv") as file:
        for row in csv.DictReader(file):
            pooled.setdefault((row["experiment"], int(row["players"]), row["market"]), []).append(row)
    table = {}
    for key, rows in pooled.items():
        games = sum(int(r["games"]) for r in rows)
        cell = {"games": games}
        for name in ("draws", "watched_share", "watched_wins", "after_100", "trades"):
            cell[name] = sum(int(r["games"]) * float(r[name]) for r in rows) / games
        cell["watched_ci"] = math.sqrt(sum((int(r["games"]) * float(r["watched_ci"])) ** 2 for r in rows)) / games
        table[key] = cell
    return table


def games(experiment, market, n):
    """The games themselves, for the cells that keep them."""
    for path in sorted(RAW.glob(f"{experiment.replace(':', '-')}-{market}-{n}-*.games.csv")):
        with open(path) as file:
            for row in csv.DictReader(file):
                for name in ("rounds", "alive", "trades", "first_trade"):
                    row[name] = int(row[name])
                for name in ("out_round", "out_square", "out_to", "first_set", "first_set_round", "worth"):
                    row[name] = [int(x) for x in row[name].split("|")]
                yield row


def deals(experiment, market, n):
    for path in sorted(RAW.glob(f"{experiment.replace(':', '-')}-{market}-{n}-*.deals.csv")):
        with open(path) as file:
            for row in csv.DictReader(file):
                for name in ("parties", "pays", "to"):
                    row[name] = [int(x) for x in row[name].split("|")]
                for name in ("before", "after", "final"):
                    row[name] = [float(x) for x in row[name].split("|")]
                row["round"] = int(row["round"])
                yield row


def percent(x, digits=0):
    return f"{100 * x:.{digits}f}%"


def wilson(x, n, z=1.96):
    """A 95% interval for a proportion that stays honest near 0 and 1."""
    middle = (x + z * z / (2 * n)) / (1 + z * z / n)
    half = z / (1 + z * z / n) * math.sqrt(x * (1 - x) / n + z * z / (4 * n * n))
    return max(0.0, middle - half), min(1.0, middle + half)


def draw_rate(cell):
    low, high = wilson(cell["draws"], cell["games"])
    return f"{100 * cell['draws']:.1f}% ({100 * low:.1f}–{100 * high:.1f})"


class Report:
    def __init__(self):
        self.lines = []

    def text(self, *lines):
        self.lines += [*lines, ""]

    def table(self, header, rows):
        self.lines.append("| " + " | ".join(str(x) for x in header) + " |")
        self.lines.append("|" + "---|" * len(header))
        self.lines += ["| " + " | ".join(str(x) for x in row) + " |" for row in rows]
        self.lines.append("")


def lengths(out, table):
    out.text("## Draws, by what counts as a trade", "Share of games with two or more players left at the end.")
    rows = []
    for market in MARKETS:
        row = [market]
        for n in PLAYERS:
            c = table.get(("lengths", n, market))
            row.append(draw_rate(c) if c else "")
        rows.append(row)
    out.table(["market", *PLAYERS], rows)

    out.text("## Game length, in rounds", "Decided games only: 10th percentile / median / 90th percentile; then how many "
             "of all games are decided within 30, 60, 100 and 200 rounds.")
    rows = []
    for market in ("none", "thumb", "swaps", "threeway"):
        for n in PLAYERS:
            sample = [(g["rounds"], g["alive"]) for g in games("lengths", market, n)]
            ended = sorted(r for r, alive in sample if alive == 1)
            if len(ended) < 20:
                continue
            at = lambda q: ended[int(q * (len(ended) - 1))]
            rows.append([market, n, len(sample), f"{at(.1)} / {at(.5)} / {at(.9)}",
                         *[percent(sum(r <= h for r in ended) / len(sample)) for h in (30, 60, 100, 200)]])
    out.table(["market", "players", "games", "rounds", "by 30", "by 60", "by 100", "by 200"], rows)


def outcomes(out):
    out.text("## Who wins, by seat", "Share of decided games won from each seat; the first seat moves first.")
    rows = []
    for market in ("none", "swaps"):
        for n in PLAYERS:
            wins = Counter(g["out_round"].index(-1) for g in games("lengths", market, n) if g["alive"] == 1)
            total = sum(wins.values())
            if total >= 100:
                rows.append([market, n, total, percent(1 / n, 1), *[percent(wins[i] / total, 1) for i in range(n)], *[""] * (8 - n)])
    out.table(["market", "players", "decided", "fair", *[f"seat {i}" for i in range(1, 9)]], rows)

    out.text("## How games go", "First bankruptcy (median round, among games with one), players left in a draw, and the "
             "richest survivor's share of the wealth in a draw.")
    rows = []
    for market in ("none", "swaps"):
        for n in PLAYERS:
            first, left, lead, count = [], Counter(), [], 0
            for g in games("lengths", market, n):
                count += 1
                outs = [r for r in g["out_round"] if r >= 0]
                if outs:
                    first.append(min(outs))
                if g["alive"] > 1:
                    left[g["alive"]] += 1
                    lead.append(max(g["worth"]) / sum(g["worth"]))
            if not count:
                continue
            drawn = sum(left.values())
            rows.append([market, n, percent(len(first) / count), sorted(first)[len(first) // 2] if first else "",
                         ", ".join(f"{k}: {percent(v / drawn)}" for k, v in sorted(left.items())) if drawn else "",
                         percent(sum(lead) / len(lead)) if lead else ""])
    out.table(["market", "players", "anyone bankrupt", "first at round", "players left in a draw", "leader's wealth"], rows)

    out.text("## What wins", "How often the first player to complete a color group goes on to win outright, by group, over "
             "all player counts, next to a fair share.")
    for market in ("none", "swaps"):
        got, won, fair = Counter(), Counter(), Counter()
        for n in PLAYERS:
            for g in games("lengths", market, n):
                sets = [(r, i) for i, r in enumerate(g["first_set_round"]) if r >= 0]
                if not sets:
                    continue
                _, i = min(sets)
                group = g["first_set"][i]
                got[group] += 1
                fair[group] += 1 / n
                won[group] += g["alive"] == 1 and g["out_round"][i] < 0
        out.table([f"first group ({market})", "games", "won", "fair share"],
                  [[GROUPS[k], got[k], percent(won[k] / got[k]), percent(fair[k] / got[k])] for k in sorted(got)])

    out.text("## What kills", "Where the bankrupt stood when they went under, over all player counts.")
    rows = {}
    for market in ("none", "swaps"):
        where = Counter()
        for n in PLAYERS:
            for g in games("lengths", market, n):
                for r, square, to in zip(g["out_round"], g["out_square"], g["out_to"]):
                    if r >= 0:
                        where[GROUPS[GROUP_OF[square]] if to >= 0 and square in GROUP_OF else "taxes, cards and fines"] += 1
        total = sum(where.values()) or 1
        rows[market] = {k: v / total for k, v in where.items()}
    names = [*GROUPS, "taxes, cards and fines"]
    out.table(["bankrupted on", *rows], [[k, *[percent(rows[m].get(k, 0), 1) for m in rows]] for k in names])


def strategies(out, table):
    names = list(dict.fromkeys(k[0].split(":", 1)[1] for k in table if k[0].startswith("lone:")))
    for kind, title in (("lone", "One player tries it at a table that buys everything"),
                        ("half", "Half the table tries it against a half that buys everything")):
        for market in ("none", "thumb", "swaps"):
            rows = []
            for name in names:
                row = [name]
                for n in PLAYERS:
                    c = table.get((f"{kind}:{name}", n, market))
                    if not c:
                        row.append("")
                        continue
                    edge, error = n * c["watched_share"] - 1, n * c["watched_ci"]
                    mark = "**" if abs(edge) > error else ""
                    row.append(f"{mark}{100 * edge:+.1f}{mark}")
                if any(row[1:]):
                    rows.append(row)
            if rows:
                out.text(f"## {title}: {market}", "Share of the win above or below a fair one, in percent of the fair share. "
                         "Bold is beyond the 95% interval.")
                out.table(["strategy", *PLAYERS], rows)


def equilibria(out, table):
    out.text("## Which strategy survives", "For each strategy played by a whole table: the best a lone deviator can do, "
             "relative to a fair share, and with which strategy. Nothing above zero means nobody has a reason to change.")
    field = list(dict.fromkeys(k[0][7:].split("<")[0] for k in table if k[0].startswith("invade:")))
    for market in ("none", "thumb"):
        rows = []
        for base in field:
            row = [base]
            for n in PLAYERS:
                best = max(((n * c["watched_share"] - 1, n * c["watched_ci"], rival) for rival in field if rival != base
                            for c in [table.get((f"invade:{base}<{rival}", n, market))] if c), default=None)
                row.append(f"{100 * best[0]:+.1f} {best[2]}" if best else "")
            rows.append(row)
        out.table([f"everybody plays ({market})", *PLAYERS], rows)


def trading(out, table):
    out.text("## Is trading worth it?", "Share of the win per watched seat, over a fair share. In the first line two "
             "players trade and the rest never do; in the second, one player holds out and the others trade.")
    rows = []
    for name, sign in (("two-traders", 1), ("one-holdout", -1)):
        row = [name]
        for n in PLAYERS:
            c = table.get((name, n, "swaps"))
            if not c:
                row.append("")
                continue
            share, error = c["watched_share"], c["watched_ci"]
            if sign < 0:  # what is left for the holdout
                share, error = 1 - (n - 1) * share, (n - 1) * error
            row.append(f"{100 * (n * share - 1):+.0f}% ± {100 * n * error:.0f}")
        rows.append(row)
    out.table(["who", *PLAYERS], rows)

    out.text("## Do deals turn out as expected?", "Each party's share of the win before a deal, as promised by the playouts, "
             "and as it turned out. Late deals, struck after round 1000, show whether the playouts look far enough ahead.")
    rows = []
    for experiment, market in (("lengths", "sales"), ("lengths", "swaps"), ("lengths", "bundles"), ("lengths", "threeway"),
                               ("robust:anticipate", "swaps")):
        tally = defaultdict(lambda: [0, 0.0, 0.0, 0.0])
        for n in PLAYERS:
            for d in deals(experiment, market, n):
                for i in d["parties"]:
                    if i < 0:
                        continue
                    line = tally[("buys" if i in d["to"] else "sells") + (", late" if d["round"] > 1000 else "")]
                    for k, x in enumerate((1, d["before"][i], d["after"][i], d["final"][i])):
                        line[k] += x
        for role, (count, *sums) in sorted(tally.items()):
            rows.append([f"{experiment} {market}", role, count, *[percent(s / count, 1) for s in sums]])
    out.table(["deals", "party", "count", "before", "promised", "turned out"], rows)


def variations(out, table):
    for prefix, title in (("robust:", "Does the trading model matter?"), ("house:", "Rules, printed and house"), ("win-only", "A draw worth nothing")):
        rows = []
        for market in ("none", "thumb", "swaps"):
            base = [market + ", as is"] + [percent(c["draws"], 1) if (c := table.get(("lengths", n, market))) else "" for n in PLAYERS]
            found = [k for k in dict.fromkeys(k[0] for k in table if k[2] == market) if k.startswith(prefix)]
            if found:
                rows.append(base)
            for name in found:
                rows.append([f"{market}, {name.split(':')[-1]}"] + [draw_rate(c)
                            if (c := table.get((name, n, market))) else "" for n in PLAYERS])
        if rows:
            out.text(f"## {title}", "Draw rates.")
            out.table(["", *PLAYERS], rows)


def main():
    table = cells()
    out = Report()
    out.text("# Results", "Written by analyze.py; the numbers behind README.md. Intervals are 95%.")
    c = [table.get(("cornell", n, "none")) for n in PLAYERS]
    out.text("## The 2009 study's players", "Friedman et al. put two such players' draws at 12% ± 1.")
    out.table(["", *PLAYERS], [["draws", *[draw_rate(x) if x else "" for x in c]]])
    lengths(out, table)
    outcomes(out)
    strategies(out, table)
    equilibria(out, table)
    trading(out, table)
    variations(out, table)
    (RESULTS / "summary.md").write_text("\n".join(out.lines))


if __name__ == "__main__":
    main()
