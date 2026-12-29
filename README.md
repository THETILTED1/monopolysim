# monopolysim

Is Monopoly a draw when everybody plays well, and more so with more players? The rulebook plays on until one
player is left and says nothing about games that never get there. Here, a draw is a game that never ends.

**Yes for big tables: when players trade two at a time, most games with six or more never end. No for three
players: once they trade, almost every game has a winner.**

![Share of games drawn, by number of players](results/draws.svg)

| Players | No trading | Two-player swaps | Three-way deals too |
|---|---|---|---|
| 2 | 12.4% (12.0–12.8) | same | same |
| 3 | 42.8% (42.2–43.4) | 0.9% (0.5–1.7) | 1% (0–5) |
| 4 | 62.8% (62.2–63.4) | 17.4% (14.3–21.0) | 8% (4–18) |
| 5 | 75.1% (74.6–75.6) | 41.0% (36.8–45.4) | 13% (7–24) |
| 6 | 82.5% (82.0–83.0) | 59.2% (54.8–63.4) | 42% (30–54) |
| 7 | 86.5% (86.1–87.0) | 72.8% (68.7–76.5) | 58% (46–70) |
| 8 | 90.0% (89.6–90.4) | 81.4% (77.8–84.6) | 60% (47–71) |

Share of games drawn, with 95% intervals, when everybody buys everything they land on. There are at least 25,000, 500 and
60 games behind each cell. Every other number is in [results/summary.md](results/summary.md).

## Why

- **It takes a color group to ruin anyone.** Without one, rents are smaller than the $200 for passing Go, and
  everybody gets richer forever. The more players, the more thinly the lots are spread, and the fewer groups
  anyone completes.
- **Trading puts groups together, so it ends games.** With two players it changes nothing: whatever helps one
  hurts the other, so no deal suits both.
- **The salary is what keeps drawn games alive.** Without it no game was drawn at any table size,
  tested without trading and with simple swaps. Halved, it brings eight players without trading down from 90% to
  71%.

## What counts as a trade

An immediate exchange of title deeds and cash that every party agrees to. A lot can change hands only while its
color group has no buildings, and mortgaged lots go with their mortgage. Loans, rent immunity, promises and
agreements not to bid are not trades: the rulebook bans the first and describes none of the others.

A player agrees only if the deal raises their own expected share of the win, a draw being worth an equal split.
That rules out gifts and kingmaking, and so teaming up.

How much trading helps depends on the kind. Selling lots for cash alone still leaves 33% of three-player games
drawn; swapping lots for lots leaves 1%. Three-way deals go beyond what the rulebook describes, but they are
the only way here to put together a group that three players share.

If a draw is worth nothing, players take bigger risks: all 75 games ended at each table of four or fewer, and at
eight players 49% (38–60) were drawn instead of 81%.

## Is buying everything the best strategy?

Nearly. This is the share of the win for one player with the best policy a search found, at a table where the
others buy everything:

| Players | Fair share | No trading | Simple swaps |
|---|---|---|---|
| 2 | 50% | 61.3% | 72.1% |
| 3 | 33.3% | 34.6% | 38.2% |
| 4 | 25% | 26.2% | 27.1% |
| 5 | 20% | 20.4% | 20.6% |
| 6–8 | | no better | no better |

"Simple swaps" means that two players trade whenever it completes a group for both. Those policies still buy
nearly everything; they differ in how high they bid, how readily they mortgage to buy more, and how little cash
they keep when building.

- Buying only the cheap groups, or only the ones people land on most, loses at every table size.
- Holding back $500 before buying does no better at any table size, and usually worse.
- With real trading there are only 75 games behind each comparison, enough to show that being picky loses but
  not to rank policies that are close.
- Refusing to trade while everybody else does costs about half of a fair share with four or five players. With
  more, the difference is within the noise.

## How long games last, and who wins

- A game that ends typically takes 40 to 60 rounds. With no trading and eight players, only 10% are over
  within 200 rounds.
- Moving first helps. Without trading, the first of three players wins 36% of the games that end, the last 31%.
- In a drawn game usually nobody has gone bankrupt at all.

## How it works

The engine plays the US rules as printed, with auctions, building shortages, mortgages and both decks. To judge
a deal, players replay the rest of the game hundreds of times with and without it, using the same dice, and
strike the best deal in which every party clearly gains.

As a check, it plays the policy of the 2009 study below. That study put draws between two such players at 12% ± 1;
here they come to 13.3% (12.8–13.7).

## What to keep in mind

- **"Optimal" here means the best of the policies tried**, not a proven optimum.
- **The intervals cover chance, not the model.** Changing how carefully players search, how sure they must be and
  how far they look ahead did not move the draw rate by more than chance would, at 50 games each.
- **Players judge a deal as if it were the last.** Buyers are a little too hopeful as a result: they expect a 34%
  share of the win on average and end up with 31%.
- **Some deals are never tried**, such as buying one lot now to complete a group later. More trading would
  probably mean fewer draws.
- **Games stop at 2,000 rounds with trading and 10,000 without.** Playing on to 10,000 with trading did not change
  the draw rate.

## Running it

It needs CMake, Ninja, a C++23 compiler and Python 3.

```sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
ctest --test-dir build
build/monopolysim play players=4 market=swaps games=100   # one table
./experiments.py --hours 8                                # everything; stop and restart at will
./analyze.py && ./plot.py
```

## Earlier work

Friedman, Henderson, Byuen and Gutiérrez Gallardo,
[Estimating the Probability that the Game of Monopoly Never Ends](https://www.informs-sim.org/wsc09papers/036.pdf),
Winter Simulation Conference 2009. Rules: [Hasbro's 1997 booklet](https://www.hasbro.com/common/instruct/monins.pdf).
