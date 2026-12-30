"""The reduced game. Once the lots are sold, all that matters is who owns what: it gives each player's mean gain and
long-run variance per turn, those give the time of the next bankruptcy, the bankrupt's lots go to an heir, and so on
until one player is left or nobody goes broke any more."""

import math
import subprocess
from functools import lru_cache
from pathlib import Path

import numpy as np

from movement import AT, K, UTILITIES, Mover

BINARY = Path(__file__).parent.parent / "build" / "monopolysim"
BOARD = [line.split(",") for line in subprocess.run([BINARY, "board"], check=True, capture_output=True, text=True).stdout.splitlines()]
LOTS = sorted(((int(b[1]), int(b[0]), b[2], [int(x) for x in b[4:]]) for b in BOARD))  # group, square, name, rents
GROUPS = [[k for k, lot in enumerate(LOTS) if lot[0] == g] for g in range(10)]
NAMES = [LOTS[ks[0]][2] for ks in GROUPS]
RAILS, UTILS = 8, 9
HOTELS, HOUSES = 12, 32
LEAVES, SITS = Mover(False), Mover(True)
CAREFUL = 300  # players stay in jail once somebody can charge them this much


def complete(owners):
    return [g for g in range(RAILS) if len({owners[k] for k in GROUPS[g]}) == 1]


def built(owners, rng=None):
    """Houses per lot in each complete group once everybody can pay: hotels, unless the bank runs out of them. Then
    the dearest groups tend to get there first, and the rest share the houses."""
    groups = complete(owners)
    if sum(len(GROUPS[g]) for g in groups) <= HOTELS or rng is None:
        return tuple((g, 5) for g in groups)
    hotels, houses, levels = HOTELS, HOUSES, []
    for g in sorted(groups, key=lambda g: -LOTS[GROUPS[g][-1]][3][5] * rng.uniform(0.5, 1.5)):
        size = len(GROUPS[g])
        if hotels >= size:
            hotels -= size
            levels.append((g, 5))
        else:
            level = min(4, houses // size)
            houses -= level * size
            levels.append((g, level))
    return tuple(sorted(levels))


class Seat:
    """One player's prospects per turn: mean gain, variance, chance of ruin C exp(-theta x), and who inherits."""

    def __init__(self, mean, variance, heirs, theta, C):
        self.mean, self.variance, self.heirs, self.theta, self.C = mean, variance, heirs, theta, C

    def doom(self, wealth):
        return 1.0 if self.mean <= 0 else self.C * math.exp(-self.theta * wealth)


@lru_cache(4000)  # a table revisits few positions at a time; without a limit, long runs fill the memory
def seats(owners, alive, salary, levels):
    levels = dict(levels)
    charge, top = np.zeros((len(LOTS), K)), np.zeros(len(LOTS))  # what a visitor owes, per tally; and at a throw of 7
    houses, hotels = dict.fromkeys(alive, 0), dict.fromkeys(alive, 0)
    for k, (g, square, _, rents) in enumerate(LOTS):
        held = sum(owners[j] == owners[k] for j in GROUPS[g])
        if g == RAILS:
            top[k] = 25 << (held - 1)
        elif g == UTILS:
            top[k] = 7 * (10 if held == 2 else 4)
            charge[k, AT["dice", square]], charge[k, AT["ten", square]] = top[k] / 7, 10
            continue
        else:
            level = levels.get(g) if held == len(GROUPS[g]) else None
            top[k] = rents[0] if level is None else 2 * rents[0] if level == 0 else rents[level]
            if level == 5:
                hotels[owners[k]] += 1
            elif level:
                houses[owners[k]] += level
        charge[k, AT["rent", square]] = top[k]

    mover = {i: SITS if any(top[k] >= CAREFUL for k in range(len(LOTS)) if owners[k] != i) else LEAVES for i in alive}
    estate = {i: sum((charge[k] for k in range(len(LOTS)) if owners[k] == i), np.zeros(K)) for i in alive}
    out = {}
    for i in alive:
        others = [j for j in alive if j != i]
        own = -sum((estate[j] for j in others), np.zeros(K))
        own[AT["go"]], own[AT["bank"]] = salary, 1
        own[AT["house"]], own[AT["hotel"]] = -houses[i], -hotels[i]
        own[AT["pay each"]], own[AT["from each"]] = -50 * len(others), 10 * len(others)
        mean, variance = own @ mover[i].mean, own @ mover[i].cov @ own
        theirs = estate[i].copy()
        theirs[AT["pay each"]], theirs[AT["from each"]] = 50, -10
        for j in others:
            mean += theirs @ mover[j].mean
            variance += theirs @ mover[j].cov @ theirs
        # The last bill comes from each creditor about in proportion to what they charge. -1 is the bank, for taxes,
        # fines, cards and repairs.
        heirs = {j: float(estate[j] @ mover[i].mean) for j in others}
        heirs[-1] = float(mover[i].mean[AT["bills"]] + hotels[i] * mover[i].mean[AT["hotel"]] + houses[i] * mover[i].mean[AT["house"]])
        big = [(k, float(charge[k] @ mover[i].mean) / top[k]) for k in range(len(LOTS)) if owners[k] != i and top[k] >= 100]
        gets = [(k, float(charge[k] @ LEAVES.mean) / top[k] * len(others)) for k in range(len(LOTS)) if owners[k] == i and top[k] >= 100]
        out[i] = Seat(float(mean), float(variance), heirs,
                      *lundberg(float(mean), float(variance), [(p, top[k]) for k, p in big], [(p, top[k]) for k, p in gets]))
    return out


def lundberg(mean, variance, bills, gets):
    """The root theta of E exp(-theta gain) = 1 and the constant C in P(ruin) = C exp(-theta wealth). Bills and
    incomes of $100 and more come one by one, at random times; the rest is Brownian."""
    if mean <= 0:
        return 0.0, 1.0
    rest = max(200.0, variance - sum(p * r * r for p, r in bills + gets))
    drift = mean + sum(p * r for p, r in bills) - sum(p * r for p, r in gets)

    def f(t):
        return (-drift * t + rest * t * t / 2 + sum(p * math.expm1(min(50, t * r)) for p, r in bills)
                + sum(p * math.expm1(-t * r) for p, r in gets))

    def slope(t):
        return -drift + rest * t + sum(p * r * math.exp(min(50, t * r)) for p, r in bills) - sum(p * r * math.exp(-t * r) for p, r in gets)

    high = 2e-3 * mean / variance
    while f(high) < 0:
        high *= 2
    low = high / 2
    for _ in range(40):
        middle = (low + high) / 2
        low, high = (middle, high) if f(middle) < 0 else (low, middle)
    return high, min(1.0, mean / max(1e-9, slope(high)))


def ruin_time(wealth, seat, rng):
    """When a Brownian motion that does go under gets there: an inverse Gaussian time."""
    mean, shape = wealth / max(1e-6, abs(seat.mean)), wealth * wealth / seat.variance
    y = rng.gauss(0, 1) ** 2
    x = mean + mean * mean * y / (2 * shape) - mean / (2 * shape) * math.sqrt(4 * mean * shape * y + mean * mean * y * y)
    return x if rng.random() <= mean / (mean + x) else mean * mean / x


def auction(owners, lots, alive, rng):
    """The bank sells a bankrupt's lots: the last of a group to whoever has the rest, others to anyone."""
    owners = list(owners)
    for k in lots:
        owners[k] = -1
    for k in lots:
        rest = {owners[j] for j in GROUPS[LOTS[k][0]] if j != k}
        owners[k] = rest.pop() if len(rest) == 1 and -1 not in rest else rng.choice(alive)
    return tuple(owners)


def play(owners, wealth, salary, rng, luck=True):
    """Who is left in the end. Without luck, only players who lose money on average go broke, soonest first."""
    owners, wealth, alive = tuple(owners), [max(1.0, w) for w in wealth], tuple(i for i, w in enumerate(wealth) if w >= 0)
    while len(alive) > 1:
        now = seats(owners, alive, salary, built(owners, rng))
        broke, when = None, math.inf
        for i in alive:
            if now[i].mean > 0 and (not luck or rng.random() > now[i].doom(wealth[i])):
                continue
            t = ruin_time(wealth[i], now[i], rng) if luck else wealth[i] / max(1e-9, -now[i].mean)
            if t < when:
                broke, when = i, t
        if broke is None:
            break
        for i in alive:
            noise = rng.gauss(0, 1) * math.sqrt(now[i].variance * when) if luck else 0
            wealth[i] = max(0.1 * wealth[i], wealth[i] + now[i].mean * when + noise)
        heir = rng.choices(list(now[broke].heirs), list(now[broke].heirs.values()))[0]
        alive = tuple(i for i in alive if i != broke)
        lots = [k for k, i in enumerate(owners) if i == broke]
        owners = auction(owners, lots, alive, rng) if heir < 0 else tuple(heir if i == broke else i for i in owners)
    return alive


def forecast(owners, wealth, salary, rng, samples=30, luck=True):
    """The chance of a draw."""
    return sum(len(play(owners, wealth, salary, rng, luck)) > 1 for _ in range(samples)) / samples
