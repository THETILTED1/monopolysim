#!/usr/bin/env python3
"""Draws results/draws.svg from results/cells.csv. Standard library only."""

from analyze import PLAYERS, RESULTS, cells, wilson

W, H, LEFT, RIGHT, TOP, BOTTOM = 720, 420, 52, 150, 74, 48
SERIES = [("none", "No trading", "#257de0"), ("swaps", "Two-player swaps", "#f47230"),
          ("threeway", "Three-way deals too", "#00b894")]


def x(n):
    return LEFT + (n - 2) * (W - LEFT - RIGHT) / 6


def y(share):
    return TOP + (1 - share) * (H - TOP - BOTTOM)


def main():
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


if __name__ == "__main__":
    main()
