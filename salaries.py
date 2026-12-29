#!/usr/bin/env python3
"""Maps draws over salaries and table sizes, and tests a rule that foretells them. Takes about 15 minutes.

Writes results/salaries.csv, one line per cell. Once every lot is sold (or, with real trading, at round 30) the
rule says from the deeds alone whether the game will ever end; then the game is played out. The columns: games;
games still going at that point; draws among all games, and among those; how many of those three rules call right
("nobody has a color group", "nobody loses money on average", and the rule itself, which also plays out who goes
broke); draws the rule foretells; draws expected when luck is counted in; and games and draws by the least any
player gains per turn, in steps of $5.
"""

import subprocess
from pathlib import Path

ROOT = Path(__file__).parent
SALARIES = [0, 25, 50, 75, 100, 125, 150, 175, 200, 250, 300, 400, 600, 1000]
HEADER = "players,market,salary,games,live,draws,live_draws,group_right,drift_right,rule_right,rule_draws,luck_draws,by_drift\n"

cells = [dict(players=n, market=market, salary=salary, games=5000, limit=5000)
         for market in ("none", "thumb") for n in range(2, 9) for salary in SALARIES]
cells += [dict(players=n, market="swaps", salary=200, games=200, limit=2000, at=30) for n in range(3, 9)]
cells += [dict(players=n, market="swaps", salary=100, games=100, limit=2000, at=30) for n in (4, 6, 8)]

with open(ROOT / "results" / "salaries.csv", "w") as out:
    out.write(HEADER)
    for cell in cells:
        out.write(subprocess.run([ROOT / "build" / "monopolysim", "forecast", "seed=11", *[f"{k}={v}" for k, v in cell.items()]],
                                 check=True, capture_output=True, text=True).stdout)
        out.flush()
