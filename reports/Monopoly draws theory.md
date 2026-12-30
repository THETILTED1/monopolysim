# Why the rule foretells draws, and when it fails

This explains the rule in the README: build every complete group, take out whoever loses money soonest, pass their
lots on, repeat. It covers why that works, how far it is a theorem, and where it has to go wrong. The checks behind
the numbers are in [results/theory.md](../results/theory.md).

## In short

- **Rent cannot make the table richer or poorer.** It only moves money between players. Only the bank adds money, and
  it pays every player about the same. So a player loses money exactly when their rents trail the table's average by
  more than the bank's payments can cover.
- **If anyone loses money, somebody goes broke for certain. If everyone gains, there is a chance that nobody ever
  does**, and it approaches 1 as fortunes grow. For an idealized game this is a theorem.
- **When one player inherits everything, nobody else can gain by it**, because a paying customer has left. That is why
  one bankruptcy can set off the next, and why the rule has to follow them in order.
- **More players draw more because groups get rarer**, not because rents weigh less on each player. Once somebody
  holds a built-up group, a player without one is in as much trouble at a table of eight as at a table of three.
- **Trading helps the traders only at the expense of the rest of the table.** With two players there is no rest of
  the table, so there is nothing to gain.
- **The rule fails where averages are not enough**: small fortunes, players close to break-even, and not knowing who
  the heir will be. Adding luck and random heirs, with nothing fitted to the games, brings the expected share of draws
  within two points of the full simulation in 31 of the 33 settings tried. Averages alone manage 11.

## 1. What a player gains per turn

Freeze the game at a moment when every lot is sold and built on. Let $m$ players be alive. Write $o_i$ for what
player $i$'s lots charge, on average, per turn of one opponent: each lot's rent times how often it is landed on. Call
it their *rent roll*, and let $O=\sum_i o_i$. Let $\beta$ be what the bank pays a player per turn: salary and cards,
less taxes, jail fees and repairs.

In one round, player $i$ collects $o_i$ from each of the $m-1$ others and pays the others' rolls once:

$$\mu_i=\beta+(m-1)\,o_i-(O-o_i)=\beta+m\,o_i-O .$$

Everything below follows from this line. ($\beta$ differs slightly between players, through repairs and through
whether they sit in jail. The checks include that.)

**Rents cancel.** Adding up, $\sum_i\mu_i=m\beta$. The table as a whole gains exactly what the bank pays.

**Who loses.** $\mu_i<0$ exactly when $o_i<O/m-\beta/m$: when a roll trails the average by more than $\beta/m$.

**When nobody can.** Since $o_i\ge 0$, every $\mu_i\ge\beta-O$. If all rents together come to less than $\beta$, nobody
loses money, whoever owns what. At a \$200 salary $\beta$ is about \$35 a turn. If nobody has a complete street group or
all four railroads, the 28 lots together charge only \$18 to \$29. That is the precise sense in which it takes a group to
ruin anyone.

**When two can live together.** For $m=2$, $\mu_1=\beta+o_1-o_2$. Both gain exactly when $|o_1-o_2|<\beta$: the two
estates must be nearly equal, however large they are.

## 2. What a bankruptcy does to the others

Say $i$ goes broke and $k$ inherits everything. Putting the lots together may complete groups, which raises the heir's
roll by a further $\Delta\ge 0$. Substituting into the formula, for everyone else

$$\mu_j'=\mu_j-o_j-\Delta\;\le\;\mu_j ,$$

and for the heir

$$\mu_k'=\mu_k-o_k+(m-1)\,o_i+(m-2)\,\Delta .$$

- **Only the heir can gain.** Everyone else loses the rents the departed used to pay them, and faces the same estates
  or worse ones. Even the heir can end up worse off, if the departed paid them more than the new lots bring in.
- **So a player who loses money is doomed unless they inherit.**
- **A player who gains can still be dragged under later.** The first version of the rule only looked at who loses
  money now. It missed these, which is why the second step was needed.
- **The order matters.** Whoever goes first cannot inherit from the rest. Removing all the losers at once would give
  wrong answers.

There are two exceptions. If the last bill is owed to the bank, the lots are auctioned, and a group that is split up
in the auction relieves everybody. And if hotels have run out, those of the departed go back in the box, where a
third player can buy them.

## 3. How far the rule is a theorem

The theorems are about an idealized game:

- every lot is sold, and nobody trades;
- who owns what decides what is built, and it is built at once;
- a player short of cash borrows against their property at what the bank would pay for it, and is broke when their
  *fortune*, cash plus that value, is gone;
- cards are drawn afresh each time.

**Theorem 1 (one stage).** Fix who owns what, with $m\ge2$ players alive.

1. If some $\mu_i\le 0$, somebody goes broke with probability 1.
2. If every $\mu_i>0$, there are constants $C_i,\theta_i>0$ such that, from fortunes $x_i$,

$$P(\text{nobody ever goes broke})\;\ge\;1-\sum_i C_i\,e^{-\theta_i x_i}.$$

With $n$ players there are at most $n-1$ bankruptcies. So a game ends with certainty unless some sequence of heirs
leads to a position where at least two players are alive and all of them gain. The rule looks for such a position along
one route: the likeliest heir at each step.

The theorem also settles the case with no salary. Then $\beta<0$, the gains add up to less than zero, somebody always
loses, and every game ends.

The real games agree. At the normal salary, 93% to 95% of the players who went broke were losing money on average at the
time, and 99.5% when everybody entered this stage with 16 times the money. In the draws that could be traced to the end,
every player left was gaining.

**Theorem 2 (the whole game, large fortunes).** Multiply all fortunes by $L$, and let the rule use the heirs that
actually occur. Suppose that, whoever the heirs are, no gain is ever exactly zero and no two players are ever due to go
broke at the same moment. Suppose also that auction prices stay bounded as $L$ grows. Then the probability that the
rule ever names the wrong player to go next, or is wrong about whether anyone will, is at most $Ce^{-\kappa L}$.

In words: the rule is the law of large numbers for Monopoly. A fortune of size $L$ follows a straight line of slope
$\mu_i$, so whoever's line reaches zero first goes first.

**What Theorem 2 leaves random is the heir.** The heir is whoever charges the last bill, and that stays a matter of
chance however rich everybody is. So the full answer is a tree of possible heirs. The published rule follows one branch
of it.

## 4. Who inherits

If income arrived smoothly and bills of size $r_k$ came at rate $p_k$, the probability that a bill of kind $k$ is the
last would be

$$\frac{p_k}{|\mu|}\left[r_k-\frac{1-e^{-\Phi r_k}}{\Phi}\right],$$

where $\Phi>0$ solves $E\,e^{\Phi\cdot\text{gain}}=1$. For bills much larger than $1/\Phi$ this is proportional to
$p_kr_k$, what that creditor collects on average. For much smaller ones it is proportional to $p_kr_k^2$. So **each
creditor delivers the last blow roughly in proportion to what they collect, with extra weight on large bills.** The bank
counts as a creditor too, through taxes and cards.

The rule's guess, "the opponent who charges the most", is right more than nine times in ten at the normal salary. With
eight players and a \$75 salary it is right only half the time. The salary then no longer covers even the rents of split
groups, so players go broke on small bills, and taxes are among the largest of them.

## 5. Why more players draw more

Take a player who owns no group but has a fair share of the split lots. They gain about $\beta-h$ per turn when one
opponent holds a built-up group with roll $h$. The number of players does not appear. **A large table does not dilute a
group.** At a \$200 salary every street group except brown has $h>\beta$, so each is fatal to nearly everyone without a
group. The four railroads are fatal only to players with much less than their share of the other lots, and the two
utilities to nobody.

So what matters is whether groups exist, and those become rare quickly. If the lots were dealt at random among $n$
players, the expected number of complete street groups would be

$$\frac2n+\frac6{n^2},$$

which bounds the chance that there is one at all. Real games avoid groups better than that. The main reason is that
players take turns, so everybody ends up with about the same number of lots and nobody has enough to fill groups by
chance.

- **Nobody has a group when the lots run out:** 14% of such tables with two players, 56% with four, 81% with eight.
  They are drawn 96% to 99.9% of the time.
- **Somebody has a group:** drawn 13% of the time with two players, rising to 45% with eight. More players means more
  chances that two groups end up in different hands and in balance.

**A forecast without playing Monopoly at all.** Let players walk the board, keep whatever they land on first, start
with \$1,500 each, and then apply the theory of section 8. No auctions, no mortgages, no decisions. As a share of all
games, without trading:

| Players | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|
| Theory alone | 13.7% | 44.2% | 60.9% | 76.3% | 82.2% | 86.8% | 88.4% |
| Full simulation | 12.5% | 42.8% | 63.0% | 75.0% | 82.2% | 86.8% | 90.0% |

So the way draws rise with the number of players follows from three things: who lands where first, the rents, and the
salary.

## 6. Why trading ends games

Suppose a swap completes groups and raises the total of all rents by $\Delta O>0$. From the formula in section 1:

- every outsider loses $\Delta O$ per turn;
- the two traders together gain $(m-2)\,\Delta O$ per turn, less repairs.

Three things follow.

1. **With two players there is nothing to gain**, because $m-2=0$. The same holds for chances of winning whenever a
   draw counts as half a win and both judge the odds alike, since the two shares then add up to 1. If draws were worth
   nothing, this argument would fail and two players could find deals.
2. **With three or more, the pair gains together and the rest of the table pays.** That leaves room for a deal but does
   not guarantee one. If the two groups are far apart, one trader still ends up losing money, and a single payment of
   cash can only make up for so much.
3. **It usually has to be a swap.** A player with no group who sells the last lot of a dangerous one gets a fixed sum
   once and loses money every turn from then on. By Theorem 1 no price saves them unless they inherit. That is why
   letting players sell for cash alone leaves far more games drawn than letting them swap.

So a table is as good as drawn if nobody has a group and no two players hold two whole groups between them. That is the
case for 0.2% of tables with three players, 29% with five and 71% with eight. It is a floor for the draw rate with
swaps, which came to 1%, 41% and 78%. The rest are tables where groups exist but ended up in balance.

The number of players therefore works twice. Dealt at random, the expected number of swaps on offer falls from 13 with
two players to 0.2 with eight, even faster than the number of groups.

Letting the players of the reduced game in section 8 trade gives the same picture. From tables where every lot has just
been sold:

| Players | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|
| Theory, no trading | 31% | 50% | 68% | 80% | 81% | 87% | 89% |
| Theory, with trading | 31% | 2% | 21% | 54% | 64% | 78% | 81% |
| Full simulation, with trading | 29% | 1% | 17% | 55% | 61% | 74% | 81% |
| Deals per game in theory | 0.00 | 1.38 | 0.86 | 0.46 | 0.24 | 0.12 | 0.15 |

There are only 140 tables behind each column, so every share here can be off by several points through chance alone.

## 7. The salary

The formula gives the salary at which each group stops being fatal. Below about \$32 the bank takes more than it pays,
and every game ends. Above \$119 with the railroads and utilities split up, or \$173 with three railroads and both
utilities in one hand each, a table without street groups makes nobody lose money. After that, a player who owns nothing at all can live with one group in one hand, fully built, from:

| Group | Salary | Group | Salary |
|---|---|---|---|
| utilities | \$131 | dark blue | \$597 |
| brown | \$203 | orange | \$600 |
| four railroads | \$243 | red | \$641 |
| light blue | \$339 | yellow | \$641 |
| pink | \$462 | green | \$696 |

The printed \$200 sits just under the first street group. At that salary, almost any street group decides the game.

## 8. When the rule fails, and how to repair it

Theorem 2 says where to look: wherever fortunes are small compared with the swings, a gain is close to zero, or
different heirs lead to different endings.

| Where | Why | What was seen |
|---|---|---|
| Two players | Fortunes are small and groups common. A gaining player can still be ruined by bad luck. | Averages alone say 42% drawn; 23% were. With 16 times the money, 38% were. |
| Low salaries | Everyone is near break-even, so signs are fragile and bankruptcies take thousands of rounds. | At \$75, even the repaired rule calls only 86% (four players) and 81% (eight) right. |
| Heirs | Different heirs can lead to different endings. This does not go away with wealth. | At \$75 and eight players the likeliest heir inherits only half the time. |
| Hotels run out | Two people holding every group need more than the 12 hotels in the box. | Some groups stay at houses, and which ones is partly luck. |
| Deals made afterwards | The rule assumes that ownership only changes by bankruptcy. | From round 30 with real trading, averages alone still call 92% to 96% right. |

**The repair.** Keep the rule and put the luck back in, using the theory alone:

1. Work out each player's exact mean and long-run variance per turn, from a Markov chain of the piece around the board.
2. A gaining player goes broke with probability about $Ce^{-\theta x}$, the standard approximation for the bound in
   Theorem 1. A loser goes broke at a random time with the right mean and spread.
3. Draw the heir in proportion to what each creditor, the bank included, collects on average.
4. Repeat until one player is left or nobody goes broke. The share of runs that end with two or more is the chance of
   a draw.

I call this the *reduced game*. It knows only who owns what and how much money each player has.

![Expected against actual share of draws](../results/theory.svg)

- **At the normal salary** it is within two points of the full simulation at every table size, with and without
  trading, and calls 95% to 100% of single games right.
- **With two players**, where averages alone are at their worst, it expects 24% draws where 23% happened.
- **It is off by the most at low salaries with four players**: 26% expected against 19% at \$75. The likely reason is that
  it lets players spend the value of their property. Really they must mortgage lots to raise cash, and mortgaged lots
  earn nothing. The gap is gone once everybody has four times the money.

The variance has to be the long-run one. Passing Go is close to regular, so its long-run variance is three to five times
smaller than it would be if turns were independent. Treating turns as independent makes players look far unluckier than
they are.

## 9. What this does and does not show

**Where the real game differs from the theorems**
- A player who runs out of cash sells houses and mortgages lots, which lowers their rents. A gaining player can become a losing one that
  way, while they still own a fortune. For the real game, read $x_i$ in Theorem 1 as cash. It then bounds the chance that
  nobody ever has to sell anything.
- Buildings take a while to go up, and cards come from a shuffled pack.

**Approximated in the reduced game**
- Players' luck is independent. In truth one player's rent is another's income, so for two players this is a little
  optimistic.
- Heirs are drawn without the extra weight on large bills. At the normal salary that gives the bank 7% of the estates
  where it gets 2% to 3%.
- An auctioned lot goes to whoever holds the rest of its group, or else to anyone.
- When hotels run out, dearer groups tend to get them first. That tendency is a guess.

**Not shown**
- That buying everything, or trading as these players do, is optimal. The theory takes ownership as given.
- That the chance of a draw tends to 1 as players are added without end. Everything here points that way, but I have
  not proved it.
- How large the constants in Theorem 2 are.
- Anything about players who learn from each other.

**Borrowed**
- Lehman and Walker state in *1000 Ways to Win Monopoly Games* (1975) that a game is drawn when the salary leaves
  everybody with positive cash flow.
- Friedman, Henderson, Byuen and Gutiérrez Gallardo (2009) compute each of two players' average gain with a Markov chain,
  and say that a losing player makes the end essentially certain.
- That two players in a zero-sum game have nothing to trade goes back to von Neumann and Morgenstern (1944). The author
  of the hobby program [sgo/the-monopoly-game](https://github.com/sgo/the-monopoly-game/blob/main/SIMULATOR.md)
  argued the same informally for Monopoly in 2026, and named split groups as
  the reason why large tables stall.
- The tools behind the theorems are standard ruin theory.

**New, as far as I could find.** This rests on web searches, not on a full review of the literature:
- following bankruptcies and heirs in order;
- the formulas in sections 2 and 6;
- the forecast of the draw rate for each number of players.

The README links the first two sources above, under [Earlier work](../README.md#earlier-work).

## Appendix: proofs in outline

**The chain.** The state is where every piece stands, and the turns left in jail, at the start of a round. This is a
finite Markov chain with a single recurrent class, and it is aperiodic, because a turn can end where it began. Each
round changes a fortune by a bounded amount whose distribution depends only on the chain's step. Let $S_t$ be
player $i$'s total gain after $t$ rounds. After somebody goes broke, let the frozen chain run on in imagination: "nobody
ever goes broke" is the same event either way.

**Theorem 1, part 1.** If $\mu_i<0$, then $S_t/t\to\mu_i$, so $S_t\to-\infty$. If $\mu_i=0$, look at $S_t$ each time the
chain returns to a fixed state. That is a random walk with mean zero. It is not constant, because two Community Chest
cards with different amounts leave every piece in the same place. So $\liminf S_t=-\infty$. Either way fortune $i$
reaches zero, unless another player's does first.

**Theorem 1, part 2.** Let $\kappa(\theta)$ be the largest eigenvalue of the matrix
$p_{ab}\,E[e^{-\theta\,\text{gain}}\mid a\to b]$, with positive eigenvector $h_\theta$. $\log\kappa$ is convex, is zero at
$\theta=0$ and has slope $-\mu_i<0$ there. It grows without bound, because the chain can go round a loop that costs
money: pay to leave jail, reach Chance, and draw "Go to Jail". So $\kappa(\theta_i)=1$ for exactly one $\theta_i>0$, and
$e^{-\theta_i S_t}h(Y_t)$ is a martingale. Let $B$ be the most a player can lose in a round, to allow for dips between
rounds. Stopping at ruin gives

$$P(\text{player } i \text{ is ever broke})\le \frac{\max h}{\min h}\,e^{\theta_i B}\,e^{-\theta_i x_i}.$$

Add up over the players. This needs no independence between them. For small gains $\theta_i\approx2\mu_i/\sigma_i^2$, with
$\sigma_i^2$ the long-run variance. $\square$

**Theorem 2.** Within a stage, solving the Poisson equation for the chain turns $S_t-\mu_i t$ into a martingale with
bounded steps plus a bounded term. By the Azuma–Hoeffding inequality, the probability that it strays by more than
$\varepsilon L$ within $TL$ rounds is at most $2e^{-c\varepsilon^2L/T}$. Outside that event every fortune stays within
$\varepsilon L$ of its line. The lines reach zero at different times, so for small $\varepsilon$ the right player goes
first, and everybody else starts the next stage within a constant times $\varepsilon L$ of the predicted fortune. An
auction moves fortunes by a bounded amount. There are at most $n-1$ stages and finitely many ways to divide the lots, so
the errors add up to $Ce^{-\kappa L}$. In the last stage all gains are positive and all fortunes are of order $L$, so
Theorem 1 applies. $\square$

**The heir formula.** Let a fortune rise smoothly at rate $c$ and fall by $r_k$ at rate $p_k$, with
$\mu=c-\sum_k p_kr_k<0$. Started from very high up, it spends an expected time $(1-e^{-\Phi y})/|\mu|\,dy$ near level $y$
before ruin. This is the standard occupation formula for a process that only jumps downwards. A bill of kind $k$ ruins it
from any level $y<r_k$, so its probability of being the last is

$$p_k\int_0^{r_k}\frac{1-e^{-\Phi y}}{|\mu|}\,dy ,$$

which gives the formula in section 4. The probabilities add up to 1 because $c\,\Phi=\sum_k p_k(1-e^{-\Phi r_k})$ by the
definition of $\Phi$.

**Swaps on offer.** With lots dealt at random, a group of two lots has exactly two owners with probability $(n-1)/n$, a
group of three with probability $3(n-1)/n^2$. Two groups that have two owners each have the same two with probability
$2/(n(n-1))$. Over the 28 pairs of groups, the expected number that one pair of players holds between them is

$$\frac{2(n-1)}{n^3}+\frac{72(n-1)}{n^4}+\frac{270(n-1)}{n^5}.$$
