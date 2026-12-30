# monopolysim

Is Monopoly a draw when everybody plays well, and more so with more players? The rulebook plays on until one
player is left and says nothing about games that never get there. Here, a draw is a game that never ends.

**Yes for big tables: when players trade two at a time, most games with six or more never end. No for three
players: once they trade, almost every game has a winner.**

![Share of games drawn, by number of players](results/draws.svg)

| Players | No trading | Two-player swaps | Three-way deals too |
|---|---|---|---|
| 2 | 12.5% (12.2–12.8) | same | same |
| 3 | 42.8% (42.4–43.2) | 0.9% (0.5–1.7) | 1% (0–5) |
| 4 | 63.0% (62.6–63.5) | 16.7% (14.5–19.1) | 7% (3–13) |
| 5 | 75.0% (74.6–75.4) | 40.9% (37.9–44.0) | 20% (14–28) |
| 6 | 82.2% (81.9–82.6) | 59.3% (56.2–62.3) | 40% (32–49) |
| 7 | 86.8% (86.5–87.1) | 71.3% (68.4–74.0) | 47% (38–56) |
| 8 | 90.0% (89.6–90.4) | 77.9% (75.2–80.4) | 53% (44–62) |

Share of games drawn, with 95% intervals, when everybody buys everything they land on. There are at least 25,000, 1,000
and 120 games behind each cell. Every other number is in [results/summary.md](results/summary.md).

## Why

- **It takes a color group to ruin anyone.** Without one, rents are smaller than the $200 for passing Go, and
  everybody gets richer forever. The more players, the more thinly the lots are spread, and the fewer groups
  anyone completes.
- **Trading puts groups together, so it ends games.** With two players it changes nothing, as long as a draw counts
  as half a win for both: whatever helps one then hurts the other, so no deal suits both.
- **The salary is what keeps drawn games alive.** Without it no game was drawn at any table size,
  tested without trading and with simple swaps. Halved, it brings eight players without trading down from 90% to
  65%.

## A rule that foretells the draws

Once every lot is sold, who owns what nearly settles whether the game will ever end:

1. Build every complete group up to hotels, and work out what each player gains per turn on average: the salary and
   the rents they collect, less the rents, taxes and repairs they pay.
2. If someone loses money, they go broke. Take out whoever goes broke soonest, give their lots to the opponent who
   charges them the most, and go back to step 1.
3. If one player is left, the game ends. If two or more are left and all of them gain, it most likely never does.

![Draws foretold by the rule against draws that happened](results/rule.svg)

| At a $200 salary unless noted | Games | Rule is right | Guessing by "does anyone have a group?" |
|---|---|---|---|
| No trading, 3–8 players | 28,742 | 98% | 89% |
| Simple swaps, 3–8 players | 25,507 | 98% | 93% |
| Real trading, 3–8 players, from round 30 | 816 | 94% | 57% |
| No trading, 3–8 players, salaries of $0 to $1,000 | 404,739 | 96% | 74% |
| No trading, 2 players | 2,576 | 85% | 89% |

Nothing in the rule is fitted to the games. It is weakest with two players, the dots farthest
below the line, where it foretells too many draws:
fortunes are small when the last lot is sold, and bad luck can still ruin a player who gains on average. It is
also weaker when the salary is so low that players barely break even. A first version left out step 2; the games above
were played afterwards, with fresh dice.

## What counts as a trade

An immediate exchange of title deeds and cash that every party agrees to. A lot can change hands only while its
color group has no buildings, and mortgaged lots go with their mortgage. Loans, rent immunity, promises and
agreements not to bid are not trades: the rulebook bans the first and describes none of the others.

A player agrees only if the deal raises their own expected share of the win, a draw being worth an equal split.
That rules out gifts and kingmaking, and so teaming up.

How much trading helps depends on the kind. Selling lots for cash alone still leaves 33% of three-player games
drawn; swapping lots for lots leaves 1%. Three-way deals go beyond what the rulebook describes, but they are
the only way here to put together a group that three players share.

If a draw is worth nothing, players take bigger risks: all 150 games ended at each table of four or fewer, and at
eight players 47% (39–55) were drawn instead of 78%.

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
- With real trading there are only 150 games behind each comparison, enough to show that being picky loses but
  not to rank policies that are close.
- Refusing to trade while everybody else does costs half of a fair share with four players and about a quarter
  with five. With more, the difference is close to the noise.

## How long games last, and who wins

- Games end fairly early or practically never. Those that end typically take 40 to 60 rounds at every table size;
  with four or more players who trade, over 90% of the games still going at round 200 never end.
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
  how far they look ahead did not move the draw rate by more than chance would, at 100 games each.
- **Players judge a deal as if it were the last.** Buyers are a little too hopeful as a result: they expect a 33%
  share of the win on average and end up with 30%.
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
./experiments.py --hours 8                                # draws and strategies; stop and restart at will
./salaries.py                                             # the rule, over many salaries
./analyze.py && ./plot.py
```

## Earlier work

- Lehman and Walker, *1000 Ways to Win Monopoly Games* (1975),
  [Appendix D](https://www.jeffreylehman.com/pdf_files_collection/1000-ways-appendices.pdf), already say that a game is
  drawn when the salary leaves every player with money coming in.
- Friedman, Henderson, Byuen and Gutiérrez Gallardo,
  [Estimating the Probability that the Game of Monopoly Never Ends](https://www.informs-sim.org/wsc09papers/036.pdf),
  Winter Simulation Conference 2009, work out what each of two players gains per turn, and how often such a game never ends.
- Sammul (University of Edinburgh, 2018) finds that trading takes four-player games from about 52% unfinished to none.
- [landlord-sim](https://github.com/nichtlegacy/landlord-sim/blob/main/docs/validation.md) (2026) has 63.3% of
  four-player games unfinished without trading, close to the 63.0% here, and none with it.
- Perfect Play's video (2026) has "roughly one game in six" at four players who make every swap that completes a group for
  both, close to the 17% here.

So how far trading cuts draws depends on what players agree to. Where it leaves none, they trade by a rule of thumb.

Rules: [Hasbro's 1997 booklet](https://www.hasbro.com/common/instruct/monins.pdf).
