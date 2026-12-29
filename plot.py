#!/usr/bin/env python3
"""Draws results/draws.svg from results/cells.csv and results/rule.svg from results/salaries.csv. Standard library only."""

import csv

from analyze import PLAYERS, RESULTS, cells, wilson

W, H, LEFT, RIGHT, TOP, BOTTOM = 720, 420, 52, 150, 74, 48
SERIES = [("none", "No trading", "#257de0"), ("swaps", "Two-player swaps", "#f47230"),
          ("threeway", "Three-way deals too", "#00b894")]


def x(n):
    return LEFT + (n - 2) * (W - LEFT - RIGHT) / 6


def y(share):
    return TOP + (1 - share) * (H - TOP - BOTTOM)


def draws():
    table = cells()
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="system-ui, sans-serif" font-size="13" fill="#666666">',
           f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
           f'<text x="16" y="28" font-size="17" font-weight="600" fill="#191919">From three players up, bigger tables draw more often</text>',
           f'<text x="16" y="49">Share of games drawn when everybody buys everything, with 95% intervals</text>']
    for tick in range(0, 101, 25):
        out.append(f'<line x1="{LEFT}" x2="{W - RIGHT}" y1="{y(tick / 100):.1f}" y2="{y(tick / 100):.1f}" stroke="#e6e6e6"/>')
        out.append(f'<text x="{LEFT - 10}" y="{y(tick / 100) + 4:.1f}" text-anchor="end">{tick}%</text>')
    for n in PLAYERS:
        out.append(f'<text x="{x(n):.1f}" y="{H - BOTTOM + 20}" text-anchor="middle">{n}</text>')
    out.append(f'<text x="{(x(2) + x(8)) / 2:.1f}" y="{H - 8}" text-anchor="middle">Players</text>')
    for k, (market, label, color) in enumerate(SERIES):
        # Two players never trade, so every market has the same games there; use the largest sample.
        line = [(n, table["lengths", n, "none" if n == 2 else market]) for n in PLAYERS]
        for n, cell in line:
            low, high = wilson(cell["draws"], cell["games"])
            at = x(n) + (3 * (k - 1) if n > 2 else 0)
            out.append(f'<line x1="{at:.1f}" x2="{at:.1f}" y1="{y(low):.1f}" y2="{y(high):.1f}" stroke="{color}" stroke-width="2" opacity="0.45"/>')
        out.append(f'<polyline fill="none" stroke="{color}" stroke-width="2" points="' +
                   " ".join(f"{x(n) + (3 * (k - 1) if n > 2 else 0):.1f},{y(c['draws']):.1f}" for n, c in line) + '"/>')
        for n, cell in line:
            out.append(f'<circle cx="{x(n) + (3 * (k - 1) if n > 2 else 0):.1f}" cy="{y(cell["draws"]):.1f}" r="4" fill="{color}" stroke="#ffffff" stroke-width="1.5"/>')
        last = line[-1][1]["draws"]
        out.append(f'<text x="{x(8) + 14:.1f}" y="{y(last) + 4:.1f}" fill="#191919">{label}</text>')
    out.append("</svg>")
    (RESULTS / "draws.svg").write_text("\n".join(out) + "\n")


def rule():
    """The draws the rule foretells against those that happened, one dot per market, table size and salary."""
    side, left, top = 380, 64, 74
    px, py = lambda v: left + v * side, lambda v: top + (1 - v) * side
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} 520" font-family="system-ui, sans-serif" font-size="13" fill="#666666">',
           f'<rect width="{W}" height="520" fill="#ffffff"/>',
           '<text x="16" y="28" font-size="17" font-weight="600" fill="#191919">One rule about who owns what foretells the draws</text>',
           '<text x="16" y="49">Share of games drawn, for 2 to 8 players and GO salaries of $0 to $1,000</text>']
    for tick in range(0, 101, 25):
        v = tick / 100
        out.append(f'<line x1="{px(0)}" x2="{px(1)}" y1="{py(v)}" y2="{py(v)}" stroke="#e6e6e6"/>')
        out.append(f'<text x="{left - 10}" y="{py(v) + 4}" text-anchor="end">{tick}%</text>')
        out.append(f'<text x="{px(v)}" y="{py(0) + 20}" text-anchor="middle">{tick}%</text>')
    out.append(f'<line x1="{px(0)}" y1="{py(0)}" x2="{px(1)}" y2="{py(1)}" stroke="#9c9c9c" stroke-dasharray="4 4"/>')
    out.append(f'<text x="{px(0.5)}" y="{py(0) + 42}" text-anchor="middle">Foretold by the rule</text>')
    out.append(f'<text transform="translate(16 {py(0.5)}) rotate(-90)" text-anchor="middle">Drawn</text>')
    with open(RESULTS / "salaries.csv") as file:
        cells = list(csv.DictReader(file))
    for k, (market, label, color) in enumerate([("none", "No trading", "#257de0"), ("thumb", "Simple swaps", "#00b894"),
                                                ("swaps", "Real trading", "#f47230")]):
        for c in cells:
            if c["market"] == market and int(c["live"]) > 0:
                x, y = (int(c[name]) / int(c["live"]) for name in ("rule_draws", "live_draws"))
                out.append(f'<circle cx="{px(x):.1f}" cy="{py(y):.1f}" r="4.5" fill="{color}" stroke="#ffffff" stroke-width="1"/>')
        out.append(f'<circle cx="{px(1) + 34}" cy="{top + 20 + 24 * k}" r="4.5" fill="{color}"/>')
        out.append(f'<text x="{px(1) + 46}" y="{top + 24 + 24 * k}" fill="#191919">{label}</text>')
    out.append(f'<text x="{px(1) + 28}" y="{top + 110}">On the dashed line,</text><text x="{px(1) + 28}" y="{top + 128}">the rule is exactly right.</text>')
    out.append("</svg>")
    (RESULTS / "rule.svg").write_text("\n".join(out) + "\n")


if __name__ == "__main__":
    draws()
    rule()
