"""What one player's movement triggers per turn, exactly: long-run means and covariances over every throw and card.

A turn is a step of a Markov chain on the squares and the turns left in jail. Everything money depends on is
counted: passes of Go, cash to and from the bank, repairs, rents owed by lot. Cards are drawn afresh each time,
where the game goes through the pack, which changes the means very little. Two movers: one pays to leave jail at
once, the other sits, as the players do once somebody can charge them $300.
"""

import numpy as np

CHANCE, CHEST, RAILS, UTILITIES = (7, 22, 36), (2, 17, 33), (5, 15, 25, 35), (12, 28)
STREETS = [1, 3, 6, 8, 9, 11, 13, 14, 16, 18, 19, 21, 23, 24, 26, 27, 29, 31, 32, 34, 37, 39]
# "rent": landings that owe the lot's rent, doubled at a railroad on the card. "dice": throws added up on a
# utility. "ten": the same where the card says ten times the throw. "each": cards that pay or charge all players.
KEYS = (["go", "bank", "bills", "house", "hotel", "pay each", "from each"] + [("rent", s) for s in (*STREETS, *RAILS)]
        + [(what, s) for what in ("dice", "ten") for s in UTILITIES])
AT = {key: i for i, key in enumerate(KEYS)}
STATES = [s for s in range(40) if s != 30] + ["jail 3", "jail 2", "jail 1"]
INDEX = {s: i for i, s in enumerate(STATES)}
K, N = len(KEYS), len(STATES)


def tally(**amounts):
    v = np.zeros(K)
    for key, x in amounts.items():
        v[AT[key]] = x
    return v


def one(key, x=1.0):
    v = np.zeros(K)
    v[AT[key]] = x
    return v


def bank(x):
    """Cash from the bank, or to it; what goes to it is counted once more as bills."""
    return tally(bank=x, bills=max(0, -x))


class Mover:
    """mean and cov: per turn, in the long run, for the tallies in KEYS."""

    def __init__(self, sits):
        self.sits, self.rolls = sits, {}
        P, first, second = np.zeros((N, N)), np.zeros((N, N, K)), np.zeros((N, K, K))
        for state in STATES:
            i = INDEX[state]
            P[i], first[i], squares = self.turn(state)
            second[i] = squares.sum(0)
        self.stationary = np.linalg.lstsq(np.vstack([P.T - np.eye(N), np.ones(N)]), np.r_[np.zeros(N), 1], rcond=None)[0]
        reward = first.sum(1)
        self.mean = self.stationary @ reward
        # The Poisson equation: h is what a state is still worth, over and above the mean, from here on.
        h = np.linalg.solve(np.eye(N) - P + np.outer(np.ones(N), self.stationary), reward - self.mean)
        self.once = np.einsum("i,iab->ab", self.stationary, second) - np.outer(self.mean, self.mean)
        later = np.einsum("i,ija,jb->ab", self.stationary, first, h)
        self.cov = self.once + later + later.T

    def land(self, pos, dice, card=0):
        """[(chance, next state, tally)] for a piece that has just moved to `pos`."""
        if pos in CHANCE:
            rail = 15 if pos < 15 else 25 if pos < 25 else 5
            utility = 28 if 12 < pos < 28 else 12
            ends = [(1, pos, bank(x)) for x in (50, 150, -15, 0 if self.sits else 50)]
            ends += [(1, pos, tally(house=25, hotel=100)), (1, pos, one("pay each")), (1, "jail 3", np.zeros(K))]
            throws = [((6 - abs(d - 7)) / 36, d) for d in range(2, 13)]
            for to, throw, kind in [(0, [(1, dice)], 0), (39, [(1, dice)], 0), (24, [(1, dice)], 0), (11, [(1, dice)], 0),
                                    (5, [(1, dice)], 0), (rail, [(1, dice)], 2), (rail, [(1, dice)], 2), (utility, throws, 10)]:
                go = one("go", float(to < pos))
                ends += [(q * p, end, go + v) for q, d in throw for p, end, v in self.land(to, d, kind)]
            ends += self.land(pos - 3, dice)
            return [(p / 16, end, v) for p, end, v in ends]
        if pos in CHEST:
            ends = [(1, pos, bank(x)) for x in (200, 100, 100, 100, 50, 25, 20, 10, -100, -50, -50, 0 if self.sits else 50)]
            ends += [(1, pos, tally(house=40, hotel=115)), (1, pos, one("from each")), (1, 0, one("go")), (1, "jail 3", np.zeros(K))]
            return [(p / 16, end, v) for p, end, v in ends]
        if pos == 30:
            return [(1, "jail 3", np.zeros(K))]
        if pos in UTILITIES:
            return [(1, pos, one(("ten" if card == 10 else "dice", pos), dice))]
        if ("rent", pos) in AT:
            return [(1, pos, one(("rent", pos), 2 if card == 2 else 1))]
        return [(1, pos, bank({4: -200, 38: -100}.get(pos, 0)))]

    @staticmethod
    def put(sums, p, end, v):
        i = INDEX[end]
        sums[0][i] += p
        sums[1][i] += p * v
        sums[2][i] += p * np.outer(v, v)

    @staticmethod
    def add(sums, p, rest, v):
        """What follows with chance p after `v` has been tallied."""
        sums[0][:] += p * rest[0]
        sums[1][:] += p * (rest[1] + np.outer(rest[0], v))
        cross = np.einsum("ni,j->nij", rest[1], v)
        sums[2][:] += p * (rest[2] + cross + cross.transpose(0, 2, 1) + np.einsum("n,ij->nij", rest[0], np.outer(v, v)))

    def roll(self, pos, throw):
        """The rest of a turn: chance, tally and squared tally by the state it ends in."""
        if (pos, throw) in self.rolls:
            return self.rolls[pos, throw]
        sums = np.zeros(N), np.zeros((N, K)), np.zeros((N, K, K))
        for a in range(1, 7):
            for b in range(1, 7):
                if a == b and throw == 3:
                    self.put(sums, 1 / 36, "jail 3", np.zeros(K))
                    continue
                go = one("go", float(pos + a + b >= 40))
                for p, end, v in self.land((pos + a + b) % 40, a + b):
                    if a == b and end != "jail 3":
                        self.add(sums, p / 36, self.roll(end, throw + 1), v + go)
                    else:
                        self.put(sums, p / 36, end, v + go)
        self.rolls[pos, throw] = sums
        return sums

    def turn(self, state):
        if state in range(40):
            return self.roll(state, 1)
        sums = np.zeros(N), np.zeros((N, K)), np.zeros((N, K, K))
        if not self.sits:
            self.add(sums, 1, self.roll(10, 1), bank(-50))
            return sums
        left = int(state[-1])
        for a in range(1, 7):
            for b in range(1, 7):
                if a != b and left > 1:
                    self.put(sums, 1 / 36, f"jail {left - 1}", np.zeros(K))
                    continue
                for p, end, v in self.land(10 + a + b, a + b):
                    self.put(sums, p / 36, end, v + bank(0 if a == b else -50))
        return sums


if __name__ == "__main__":
    for name, sits in (("leaves jail at once", False), ("sits in jail", True)):
        m = Mover(sits)
        go = AT["go"]
        print(f"{name}: passes Go {m.mean[go]:.4f} times a turn, variance {m.cov[go, go]:.4f} (turns independent: "
              f"{m.once[go, go]:.4f}); other bank cash {m.mean[AT['bank']]:+.2f}")
