#!/usr/bin/env python3
"""Sets the theory against the full simulation and writes results/theory.md. Needs numpy. Run it with the names of
sections to redo only those: thresholds, gains, forecasts, heirs, groups, claims, trading. All of them take half an hour."""

import random
import subprocess
import sys
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations
from pathlib import Path

from movement import AT
from reduced import BINARY, GROUPS, LEAVES, LOTS, NAMES, SITS, complete, forecast, play, seats

RESULTS = Path(__file__).parent.parent / "results"
WORKERS = 12
PLAYERS = range(2, 9)


def engine(command, **options):
    return subprocess.run([BINARY, command, *[f"{k}={v}" for k, v in options.items()]], check=True, capture_output=True,
                          text=True).stdout.splitlines()


def positions(most, **options):
    """[(players, salary, owners, cash, worth, drawn, who went broke and to whom, in order)]"""
    out = []
    for line in engine("positions", **options)[:most]:
        n, salary, owners, cash, worth, gone, to = line.split(";")
        numbers = lambda text: [int(x) for x in text.split(",")]
        cash = numbers(cash)
        worth = [w if c >= 0 else -1 for c, w in zip(cash, numbers(worth))]
        gone, to = numbers(gone), numbers(to)
        broke = [(i, to[i]) for r, i in sorted((r, i) for i, r in enumerate(gone) if r >= 0)]
        out.append((int(n), int(salary), tuple(int(x) for x in owners), cash, worth, len(broke) < int(n) - 1, broke))
    return out


def split(items):
    return [items[k::WORKERS] for k in range(WORKERS)]


def table(header, rows):
    return ["| " + " | ".join(header) + " |", "|" + "---|" * len(header), *("| " + " | ".join(map(str, row)) + " |" for row in rows), ""]


# ---- salary thresholds ----

def margin(owners, player, salary, players=6):
    """What a player gains per turn with every complete group built up to hotels."""
    return seats(owners, tuple(range(players)), salary, tuple((g, 5) for g in complete(owners)))[player].mean


def spread(given, among):
    """Every group in `given` ({group: owner}) goes to one player; the lots of the others go round `among`."""
    owners = [-1] * len(LOTS)
    for g, ks in enumerate(GROUPS):
        for turn, k in enumerate(ks):
            owners[k] = given.get(g, among[(g + turn) % len(among)])
    return tuple(owners)


def thresholds(_):
    income = [f"{m.mean[AT['go']]:.4f} x salary - ${-m.mean[AT['bank']]:.2f}" for m in (LEAVES, SITS)]
    out = [f"The bank pays a player who leaves jail at once {income[0]} a turn, and one who sits there {income[1]}.", ""]

    def survives(owners):
        """The lowest salary at which player 0, who owns nothing, does not lose money. The mean is linear in it."""
        low, high = margin(owners, 0, 0), margin(owners, 0, 1000)
        return -1000 * low / (high - low)

    bare = spread({}, (1, 2, 3, 4, 5))
    dear = list(bare)  # the most that can be charged without a street group or all the railroads
    for k, i in zip(GROUPS[8] + GROUPS[9], (1, 1, 1, 2, 3, 3)):
        dear[k] = i
    out += [f"With every group split up, a player who owns nothing breaks even at a salary of ${survives(bare):.0f}; with three railroads in "
            f"one hand and both utilities in another, at ${survives(tuple(dear)):.0f}. With one group in one hand, fully built, and the rest split:", ""]
    rows = []
    for g in range(10):
        owners = spread({g: 1}, (2, 3, 4, 5))
        rows.append([NAMES[g], f"{margin(owners, 0, 200):+.1f}", f"${survives(owners):.0f}"])
    out += table(["group", "gain a turn at $200, owning nothing", "breaks even at a salary of"], rows)
    alive = [f"{NAMES[g]} and {NAMES[h]}" for g, h in combinations(range(8), 2)
             if all(margin(spread({g: 0, h: 1}, (0, 1)), i, 200, 2) > 0 for i in (0, 1))]
    return out + [f"Two players with one street group each, the other lots shared out in turn, both gain at $200 for {len(alive)} of the 28 "
                  f"pairs of groups: {', '.join(alive)}.", ""]


# ---- mean gains ----

def compare_gains(_):
    pairs = []
    for line in engine("gains", games=420):
        n, salary, owners, houses, gains = line.split(";")
        owners, levels = tuple(int(x) for x in owners), []
        for g in complete(owners):
            here = {int(houses[k]) for k in GROUPS[g]}
            levels.append((g, here.pop() if len(here) == 1 else None))
        if any(level is None for _, level in levels):
            continue  # stuck halfway, for want of houses
        now = seats(owners, tuple(range(int(n))), int(salary), tuple(levels))
        pairs += [(now[i].mean, float(x)) for i, x in enumerate(gains.split(","))]
    errors = [got - want for want, got in pairs]
    mean = sum(errors) / len(errors)
    return ["With the lots dealt out at random and cash no object, what each player gained over 60,000 rounds against the exact mean. "
            f"{len(pairs)} players: mean error ${mean:.2f} a turn, standard deviation "
            f"${(sum((e - mean) ** 2 for e in errors) / len(errors)) ** 0.5:.2f}; the sign agrees for "
            f"{100 * sum((a > 0) == (b > 0) for a, b in pairs) / len(pairs):.1f}%.", ""]


# ---- forecasts ----

def score(chunk):
    rng, out = random.Random(1), []
    for _, salary, owners, _, worth, drawn, _ in chunk:
        out.append((drawn, forecast(owners, worth, salary, rng, 8, luck=False), forecast(owners, worth, salary, rng, 30)))
    return out


def forecasts(pool):
    common = dict(games=1400, seed=401, limit=40_000)  # near break-even, going broke takes thousands of rounds
    cells = [(f"{'simple swaps' if m == 'thumb' else 'no trading'}, {n} players", dict(players=n, market=m, **common)) for m in ("none", "thumb") for n in PLAYERS]
    cells += [(f"no trading, {n} players, ${s} salary", dict(players=n, salary=s, **common)) for n in (4, 8) for s in (50, 75, 100, 150, 600)]
    cells += [(f"no trading, {n} players, wealth x {k}", dict(common, players=n, scale=k, limit=max(40_000, 8000 * k))) for n in (2, 4, 8) for k in (4, 16)]
    cells += [(f"real trading, {n} players, from round 30", dict(players=n, market="swaps", at=30, limit=2000, games=150, seed=402)) for n in (4, 6, 8)]
    rows = []
    for label, options in cells:
        results = [x for part in pool.map(score, split(positions(1400, **options))) for x in part]
        n = len(results)
        share = lambda f: f"{100 * sum(map(f, results)) / n:.1f}%"
        rows.append([label, n, share(lambda r: r[0]), share(lambda r: r[1]), share(lambda r: r[2]),
                     share(lambda r: (r[1] > 0.5) == r[0]), share(lambda r: (r[2] > 0.5) == r[0])])
        print(rows[-1], flush=True)
    return table(["setting", "games", "drawn", "expected, averages only", "expected, reduced game", "right, averages only",
                  "right, reduced game"], rows)


# ---- who goes broke, and who inherits ----

def heirs(_):
    """Follows each game's bankruptcies until the bank gets the lots, as who buys them then is not recorded."""
    rows = []
    for n, salary, scale in ((4, 200, 1), (8, 200, 1), (4, 200, 16), (4, 100, 1), (4, 75, 1), (8, 75, 1)):
        count = lost = settled = gaining = 0
        seen, expected = [0, 0, 0], [0.0, 0.0, 0.0]  # the opponent who charges most, another one, the bank
        for _, _, owners, _, worth, drawn, broke in positions(10**9, players=n, salary=salary, scale=scale, games=3000, seed=601,
                                                              limit=max(40_000, 8000 * scale)):
            alive = tuple(i for i, w in enumerate(worth) if w >= 0)
            for i, heir in (b for b in broke if b[0] in alive):
                now = seats(owners, alive, salary, tuple((g, 5) for g in complete(owners)))[i]
                top = max((j for j in now.heirs if j >= 0), key=now.heirs.get)
                kind = lambda j: 2 if j < 0 else j != top
                count, lost = count + 1, lost + (now.mean <= 0)
                seen[kind(heir)] += 1
                for j, w in now.heirs.items():
                    expected[kind(j)] += w / sum(now.heirs.values())
                if heir < 0:
                    break
                alive = tuple(j for j in alive if j != i)
                owners = tuple(heir if j == i else j for j in owners)
            else:
                if drawn:
                    settled += 1
                    gaining += all(s.mean > 0 for s in seats(owners, alive, salary, tuple((g, 5) for g in complete(owners))).values())
        percent = lambda part: " / ".join(f"{100 * x / count:.0f}" for x in part)
        rows.append([f"{n} players, ${salary}" + (f", wealth x {scale}" if scale > 1 else ""), count, f"{100 * lost / count:.1f}%", percent(seen),
                     percent(expected), f"{100 * gaining / max(1, settled):.1f}%"])
        print(rows[-1], flush=True)
    return table(["no trading", "bankruptcies", "were losing money on average", "heir charged most / other / bank, %", "expected, %",
                  "draws where all gain at the end"], rows)


# ---- draws with and without groups ----

def stuck(owners, most):
    """No street group is complete, and no `most` or fewer players hold as many whole groups between them."""
    holders = [{owners[k] for k in GROUPS[g]} for g in range(8)]
    return not any(sum(h <= set(some) for h in holders) >= size for size in range(1, most + 1)
                   for some in combinations(range(max(owners) + 1), size))


def groups(_):
    rows, rng, even = [], random.Random(1), list(range(len(LOTS)))
    for n in PLAYERS:
        real = positions(10**9, players=n, games=6000, seed=900 + n)
        parts = [[r[5] for r in real if bool(complete(r[2])) == some] for some in (False, True)]
        share = lambda items: f"{100 * sum(items) / max(1, len(items)):.1f}%"
        dealt = []
        for _ in range(20_000):
            rng.shuffle(even)
            dealt.append((not complete([rng.randrange(n) for _ in LOTS]), not complete([k % n for k in even])))
        rows.append([n, len(real), share([r[5] for r in real]), share([not complete(r[2]) for r in real]), share([d[1] for d in dealt]),
                     share([d[0] for d in dealt]), *map(share, parts),
                     share([stuck(r[2], 2) for r in real]), share([stuck(r[2], 3) for r in real])])
        print(rows[-1], flush=True)
    return table(["players", "games", "drawn", "nobody has a group", "same, lots dealt out evenly", "same, each lot at random", "drawn if nobody has", "drawn if somebody has", "no group, and no two can swap into one",
                  "nor any three"], rows)


# ---- draws from the way lots are claimed ----

def claim(n, rng):
    """Everybody keeps the lots they land on first."""
    where = {lot[1]: k for k, lot in enumerate(LOTS)}
    owners, at, i, left = [-1] * len(LOTS), [0] * n, 0, len(LOTS)
    while left:
        for _ in range(3):
            a, b = rng.randint(1, 6), rng.randint(1, 6)
            s = (at[i] + a + b) % 40
            card = rng.randrange(16)
            if s in (7, 22, 36):
                rail = {7: 15, 22: 25, 36: 5}[s]
                s = {0: 0, 1: 39, 2: 24, 3: 11, 4: 5, 5: rail, 6: rail, 7: 28 if s == 22 else 12, 8: s - 3, 9: 30}.get(card, s)
            elif s in (2, 17, 33):
                s = {0: 0, 1: 30}.get(card, s)
            at[i] = s
            if s == 30:
                at[i] = 10
                break
            if owners[where.get(s, 0)] < 0 and s in where:
                owners[where[s]] = i
                left -= 1
            if a != b:
                break
        i = (i + 1) % n
    return tuple(owners)


def claimed(job):
    n, games, seed = job
    rng, draws, bare, dealt = random.Random(seed), 0, 0, 0
    for _ in range(games):
        owners = claim(n, rng)
        bare += not complete(owners)
        draws += len(play(owners, [1500] * n, 200, rng)) > 1
        dealt += len(play([rng.randrange(n) for _ in LOTS], [1500] * n, 200, rng)) > 1
    return draws, bare, dealt


def from_claims(pool):
    rows, games = [], 300
    for n in PLAYERS:
        parts = list(pool.map(claimed, [(n, games, 100 * n + k) for k in range(WORKERS)]))
        share = lambda k: f"{100 * sum(p[k] for p in parts) / (games * WORKERS):.1f}%"
        real = positions(10**9, players=n, games=6000, seed=101)  # only those where every lot is sold; the others end early
        drawn = sum(r[5] for r in real)
        rows.append([n, share(2), share(0), f"{100 * drawn / 6000:.1f}%", f"{100 * drawn / len(real):.1f}%", share(1),
                     f"{100 * sum(not complete(r[2]) for r in real) / 6000:.1f}%"])
        print(rows[-1], flush=True)
    return table(["players", "drawn, lots dealt at random", "drawn, first to land", "drawn, full simulation, all games",
                  "same, games that sell every lot", "no group, first to land", "every lot sold and no group, full simulation, all games"], rows)


# ---- trading inside the reduced game ----

def shares(owners, wealth, samples, seed):
    n = len(wealth)
    totals, draws = [0.0] * n, 0
    for k in range(samples):
        left = play(owners, wealth, 200, random.Random(seed * 100_003 + k))
        draws += len(left) > 1
        for i in left:
            totals[i] += 1 / len(left)
    return [t / samples for t in totals], draws / samples


def offers(owners, cash):
    """Sales that complete a group, and swaps that complete one on each side, with cash to even them out."""
    pairs = {}
    for g in range(8):
        held = tuple(sorted({owners[k] for k in GROUPS[g]}))
        if len(held) == 2:
            pairs.setdefault(held, []).append(g)
    for (i, j), groups in pairs.items():
        deals = [((g, i),) for g in groups] + [((g, j),) for g in groups]
        deals += [((a, i), (b, j)) for a in groups for b in groups if a != b]
        for deal in deals:
            after = list(owners)
            for g, to in deal:
                for k in GROUPS[g]:
                    after[k] = to
            for part in (-0.75, -0.5, -0.25, 0, 0.25, 0.5, 0.75):
                if len(deal) == 1 and (part == 0 or (part > 0) != (deal[0][1] == i)):
                    continue  # the buyer pays
                yield i, j, tuple(after), int(part * (cash[i] if part > 0 else cash[j]))


def trade(chunk):
    out = []
    for seed, (_, _, owners, cash, wealth, drawn, _) in chunk:
        cash, wealth, struck = list(cash), list(wealth), 0
        paid = lambda w, i, j, x: [v - x * (k == i) + x * (k == j) for k, v in enumerate(w)]
        before = shares(owners, wealth, 100, seed)[1]
        for _ in range(6):
            now = shares(owners, wealth, 24, seed)[0]
            field = []
            for i, j, after, x in offers(owners, cash):
                then = shares(after, paid(wealth, i, j, x), 24, seed)[0]
                field.append((min(then[i] - now[i], then[j] - now[j]), i, j, after, x))
            field = [f for f in sorted(field, reverse=True)[:4] if f[0] > -0.05]
            if not field:
                break
            now, best = shares(owners, wealth, 300, seed + 1)[0], None
            for _, i, j, after, x in field:
                then = shares(after, paid(wealth, i, j, x), 300, seed + 1)[0]
                gain = min(then[i] - now[i], then[j] - now[j])
                if gain > max(0.03, best[0] if best else 0):
                    best = gain, i, j, after, x
            if not best:
                break
            _, i, j, owners, x = best
            wealth, cash, struck = paid(wealth, i, j, x), paid(cash, i, j, x), struck + 1
        out.append((before, shares(owners, wealth, 100, seed + 2)[1], drawn, struck))
    return out


def trading(pool):
    rows = []
    for n in PLAYERS:
        found = positions(140, players=n, games=170 if n > 2 else 320, seed=501, then="swaps", limit=2000)
        results = [x for part in pool.map(trade, split(list(enumerate(found)))) for x in part]
        share = lambda k: f"{100 * sum(r[k] for r in results) / len(results):.0f}%"
        rows.append([n, len(results), share(0), share(1), share(2), f"{sum(r[3] for r in results) / len(results):.2f}"])
        print(rows[-1], flush=True)
    return table(["players", "games", "expected without trading", "expected with trading, reduced game", "drawn with trading, full simulation",
                  "deals a game, reduced game"], rows)


def figure():
    """Expected against actual draws, one dot per setting in the forecasts table."""
    rows = [[cell.strip() for cell in line.split("|")[1:-1]] for line in (RESULTS / "raw" / "theory-forecasts.md").read_text().splitlines()
            if line.startswith("| ") and "%" in line]
    side, left, top, width = 380, 64, 74, 720
    x, y = lambda v: left + v * side, lambda v: top + (1 - v) * side
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} 520" font-family="system-ui, sans-serif" font-size="13" fill="#666666">',
           f'<rect width="{width}" height="520" fill="#ffffff"/>',
           '<text x="16" y="28" font-size="17" font-weight="600" fill="#191919">Adding luck and random heirs repairs the forecast</text>',
           f'<text x="16" y="49">Share of games drawn in {len(rows)} settings: players, salaries, starting wealth, trading</text>']
    for tick in range(0, 101, 25):
        v = tick / 100
        out += [f'<line x1="{x(0)}" x2="{x(1)}" y1="{y(v)}" y2="{y(v)}" stroke="#e6e6e6"/>',
                f'<text x="{left - 10}" y="{y(v) + 4}" text-anchor="end">{tick}%</text>',
                f'<text x="{x(v)}" y="{y(0) + 20}" text-anchor="middle">{tick}%</text>']
    out += [f'<line x1="{x(0)}" y1="{y(0)}" x2="{x(1)}" y2="{y(1)}" stroke="#9c9c9c" stroke-dasharray="4 4"/>',
            f'<text x="{x(0.5)}" y="{y(0) + 42}" text-anchor="middle">Expected</text>',
            f'<text transform="translate(16 {y(0.5)}) rotate(-90)" text-anchor="middle">Drawn in the full simulation</text>']
    for k, (column, label, style) in enumerate([(3, "Averages only", 'fill="#ffffff" stroke="#f47230" stroke-width="2"'),
                                                (4, "With luck and random heirs", 'fill="#257de0" stroke="#ffffff"')]):
        out += [f'<circle cx="{x(float(row[column][:-1]) / 100):.1f}" cy="{y(float(row[2][:-1]) / 100):.1f}" r="4.5" {style}/>' for row in rows]
        out += [f'<circle cx="{x(1) + 34}" cy="{top + 20 + 24 * k}" r="4.5" {style}/>',
                f'<text x="{x(1) + 46}" y="{top + 24 + 24 * k}" fill="#191919">{label}</text>']
    (RESULTS / "theory.svg").write_text("\n".join([*out, "</svg>"]) + "\n")


SECTIONS = {"thresholds": ("Salary thresholds", thresholds), "gains": ("Mean gains", compare_gains), "forecasts": ("Forecasts", forecasts),
            "heirs": ("Who goes broke, and who inherits", heirs), "groups": ("Draws with and without groups, no trading", groups), "claims": ("Draws from the way lots are claimed", from_claims),
            "trading": ("Trading from the same positions", trading)}


def main():
    part = lambda name: RESULTS / "raw" / f"theory-{name}.md"
    with ProcessPoolExecutor(WORKERS) as pool:
        for name in sys.argv[1:] or SECTIONS:
            title, run = SECTIONS[name]
            part(name).write_text("\n".join([f"## {title}", "", *run(pool), ""]))
    (RESULTS / "theory.md").write_text("# The theory against the simulation\n\nWritten by theory/check.py. Games are followed from the moment the last lot "
                                       "is sold, unless it says otherwise.\n\n" + "\n".join(part(name).read_text() for name in SECTIONS if part(name).exists()).rstrip() + "\n")
    figure()


if __name__ == "__main__":
    main()
