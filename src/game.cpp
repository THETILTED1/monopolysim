#include "game.h"

#include <algorithm>
#include <bit>
#include <numeric>

namespace {
constexpr int Pass = 0; // the Get Out of Jail Free card's number in either deck
constexpr int ChancePass = 1, ChestPass = 2;
}

void Deck::shuffle(Rng& rng) {
    for (int k = size - 1; k > 0; --k)
        std::swap(cards[(top + k) % 16], cards[(top + rng.below(k + 1)) % 16]);
}

int Deck::draw(int pass) {
    int card = cards[top];
    top = (top + 1) % 16;
    --size;
    if (card != pass)
        putBack(card);
    return card;
}

Game::Game(std::span<const Policy* const> seats, Rules rules, std::uint64_t seed)
    : count(static_cast<int>(seats.size())), alive(count), rules(rules), rng(seed) {
    std::ranges::copy(seats, policy.begin());
    owner.fill(Bank);
    for (int i = 0; i < count; ++i)
        players[i].cash = rules.startCash;
    std::iota(chance.cards.begin(), chance.cards.end(), 0);
    std::iota(chest.cards.begin(), chest.cards.end(), 0);
    chance.shuffle(rng);
    chest.shuffle(rng);
}

void Game::reseed(std::uint64_t seed) {
    rng = Rng{seed};
    chance.shuffle(rng);
    chest.shuffle(rng);
}

// ---- turns and movement ----

void Game::playUntil(int limit) {
    while (!over() && rounds < limit)
        playTurn();
}

// Treats each player's cash as a random walk, as Friedman et al. do: with a drift d and a variance v per
// turn, both read off the board as it stands, cash c ever runs out with probability exp(-2dc/v).
bool Game::settled() const {
    if (unsold > 0)
        return false;
    bool monopolies = false;
    for (int i = 0; i < count; ++i) {
        if (!players[i].out && players[i].cash < 1000)
            return false;
        monopolies |= sets[i] != 0;
    }
    if (!monopolies)
        return true;
    // The board has to be as it will stand: nothing left to redeem, or to build while the bank has houses.
    for (int i = 0; i < count; ++i) {
        if (players[i].out)
            continue;
        if (pawned[i])
            return false;
        for (unsigned rest = sets[i]; rest; rest &= rest - 1)
            if (houses[GroupTable[std::countr_zero(rest)].lots[0]] < policy[i]->buildCap && roomToBuild(std::countr_zero(rest)))
                return false;
    }

    std::array<double, MaxPlayers> owed{}, square{}, repairs{};
    double allOwed = 0, allSquare = 0;
    for (const Group& g : GroupTable)
        for (int k = 0; k < g.size; ++k) {
            const int sq = g.lots[k], i = owner[sq];
            const double chance = Landing[sq] * RollsPerTurn, due = mortgaged[sq] ? 0 : rent(sq, 7);
            owed[i] += chance * due, allOwed += chance * due;
            square[i] += chance * due * due, allSquare += chance * due * due;
            repairs[i] += houses[sq] == 5 ? 1.1 : 0.36 * houses[sq]; // the two repair cards, per turn
        }
    for (int i = 0; i < count; ++i) {
        if (players[i].out)
            continue;
        // A turn passes Go 0.206 times and pays $6.60 in taxes and cards, net. Less a tenth, for time in jail.
        const double bank = 0.185 * rules.salary - 6.6 - repairs[i];
        const double drift = bank + owed[i] * (alive - 1) - (allOwed - owed[i]);
        const double variance = 2100 + 0.15 * rules.salary * rules.salary + square[i] * (alive - 1) + allSquare - square[i];
        if (drift <= 0 || 2 * drift * players[i].cash < 7 * variance)
            return false;
    }
    return true;
}

void Game::passDice() {
    do {
        current = (current + 1) % count;
        rounds += current == 0;
    } while (players[current].out);
}

void Game::playTurn() {
    if (players[current].out) // a trade since the last turn may have broken the player next to move
        passDice();
    const int i = current;
    Player& p = players[i];
    for (int roll = 1;; ++roll) {
        if (p.jail && wantsOut(i)) {
            if (p.passes) {
                bool fromChance = p.passes & ChancePass;
                p.passes &= ~(fromChance ? ChancePass : ChestPass);
                (fromChance ? chance : chest).putBack(Pass);
            } else {
                fee(i, Fine);
            }
            p.jail = 0;
        }
        const int a = die(), b = die();
        bool again = a == b && rules.extraRolls;
        if (p.jail) {
            again = false; // a double out of jail earns no second roll
            if (a == b) {
                p.jail = 0;
            } else if (--p.jail == 0) {
                fee(i, Fine);
                if (p.out)
                    break;
            } else {
                if (visits)
                    ++(*visits)[JailSquare];
                break;
            }
        } else if (again && roll == 3) {
            sendToJail(i);
            if (visits)
                ++(*visits)[JailSquare];
            break;
        }
        moveBy(i, a + b);
        land(i, a + b);
        if (visits)
            ++(*visits)[p.pos];
        if (p.out || over() || p.jail || !again)
            break;
    }
    if (!p.out && !over())
        manage(i);
    passDice();
}

void Game::moveBy(int i, int steps) {
    Player& p = players[i];
    p.pos += steps;
    if (p.pos >= Squares) {
        p.pos -= Squares;
        receive(i, rules.salary);
    }
}

void Game::advanceTo(int i, int sq) {
    moveBy(i, (sq - players[i].pos + Squares) % Squares);
}

void Game::sendToJail(int i) {
    players[i].pos = JailSquare;
    players[i].jail = 3;
}

bool Game::wantsOut(int i) const {
    const Player& p = players[i];
    if (!p.passes && p.cash < Fine)
        return false;
    const int fear = policy[i]->jailFear;
    return (fear > 0 && unsold > 0) || worstRent(i) < fear;
}

// `factor` scales what a card says about rent: doubled at a railroad, ten times the dice at a utility.
void Game::land(int i, int dice, int factor) {
    const int sq = players[i].pos;
    switch (Board[sq].kind) {
    case Kind::Street:
    case Kind::Rail:
    case Kind::Utility:
        if (owner[sq] == Bank)
            offer(i, sq);
        else if (owner[sq] != i && !mortgaged[sq])
            pay(i, factor == 10 ? 10 * dice : factor * rent(sq, dice), owner[sq]);
        break;
    case Kind::Chance: drawChance(i, dice); break;
    case Kind::Chest: drawChest(i); break;
    case Kind::Tax: fee(i, Board[sq].price); break;
    case Kind::GoToJail: sendToJail(i); break;
    case Kind::Nothing:
        if (sq == ParkingSquare && pot > 0)
            receive(i, pot), pot = 0;
        break;
    }
}

void Game::drawChance(int i, int dice) {
    Player& p = players[i];
    auto go = [&](int sq) { advanceTo(i, sq), land(i, dice); };
    switch (chance.draw(Pass)) {
    case Pass: p.passes |= ChancePass; break;
    case 1: go(0); break;
    case 2: go(39); break;
    case 3: go(24); break;
    case 4: go(11); break;
    case 5: go(5); break;
    case 6:
    case 7: // the nearest railroad, for twice the rent
        advanceTo(i, p.pos < 15 ? 15 : p.pos < 25 ? 25 : 5);
        land(i, dice, 2);
        break;
    case 8: // the nearest utility, for ten times a fresh throw
        advanceTo(i, p.pos > 12 && p.pos < 28 ? 28 : 12);
        land(i, die() + die(), 10);
        break;
    case 9: p.pos -= 3, land(i, dice); break;
    case 10: sendToJail(i); break;
    case 11: receive(i, 50); break;
    case 12: receive(i, 150); break;
    case 13: fee(i, 15); break;
    case 14: repairs(i, 25, 100); break;
    case 15: // chairman of the board
        for (int j = 0; j < count && !p.out; ++j)
            if (j != i && !players[j].out)
                pay(i, 50, j);
        break;
    }
}

void Game::drawChest(int i) {
    switch (chest.draw(Pass)) {
    case Pass: players[i].passes |= ChestPass; break;
    case 1: advanceTo(i, 0); break;
    case 2: sendToJail(i); break;
    case 3: receive(i, 200); break;
    case 4:
    case 5:
    case 6: receive(i, 100); break;
    case 7: receive(i, 50); break;
    case 8: receive(i, 25); break;
    case 9: receive(i, 20); break;
    case 10: receive(i, 10); break;
    case 11: fee(i, 100); break;
    case 12:
    case 13: fee(i, 50); break;
    case 14: repairs(i, 40, 115); break;
    case 15: // birthday
        for (int j = 0; j < count && !players[i].out; ++j)
            if (j != i && !players[j].out)
                pay(j, 10, i);
        break;
    }
}

void Game::repairs(int i, int perHouse, int perHotel) {
    int due = 0;
    for (int sq = 0; sq < Squares; ++sq)
        if (owner[sq] == i)
            due += houses[sq] == 5 ? perHotel : houses[sq] * perHouse;
    fee(i, due);
}

// ---- rent ----

int Game::rent(int sq, int dice) const {
    const Square& s = Board[sq];
    const int n = held[owner[sq]][s.group];
    switch (s.kind) {
    case Kind::Rail: return 25 << (n - 1);
    case Kind::Utility: return dice * (n == 2 ? 10 : 4);
    default: return s.rent[houses[sq]] * (houses[sq] == 0 && n == GroupTable[s.group].size ? 2 : 1);
    }
}

int Game::worstRent(int i) const {
    if (worstBoard[i] == board)
        return worst[i];
    int most = 0;
    for (const Group& g : GroupTable)
        for (int k = 0; k < g.size; ++k)
            if (int sq = g.lots[k]; owner[sq] != Bank && owner[sq] != i && !mortgaged[sq])
                most = std::max(most, rent(sq, 7));
    worstBoard[i] = board;
    return worst[i] = most;
}

// ---- buying ----

void Game::tally(int i, int sq, int by) {
    const int g = Board[sq].group;
    held[i][g] += by;
    pawned[i] += by * mortgaged[sq];
    if (g < StreetGroups)
        sets[i] = static_cast<std::uint8_t>((sets[i] & ~(1 << g)) | completes(i, g) << g);
    if (sets[i] && players[i].firstSet < 0) {
        players[i].firstSet = std::countr_zero(sets[i]);
        players[i].firstSetRound = rounds;
    }
    monopoly |= sets[i] != 0;
}

void Game::transfer(int sq, int to) {
    if (owner[sq] != Bank)
        tally(owner[sq], sq, -1);
    if (to != Bank)
        tally(to, sq, 1);
    unsold += (to == Bank) - (owner[sq] == Bank);
    owner[sq] = static_cast<std::int8_t>(to);
    ++deals, ++board;
}

int Game::limit(int i, int sq) const {
    const Policy& me = *policy[i];
    const int g = Board[sq].group, last = GroupTable[g].size - 1;
    double bid = me.bidPlain * me.taste[g];
    bool urgent = false;
    if (g < StreetGroups) {
        if (held[i][g] == last)
            bid = me.bidComplete, urgent = true;
        else
            for (int j = 0; j < count; ++j)
                if (held[j][g] == last)
                    bid = std::max(bid, me.bidDeny), urgent = true;
    }
    int funds = players[i].cash;
    if (urgent ? me.leverage : me.pawnToBuy)
        funds += looseValue(i);
    if (!urgent)
        funds -= std::max(me.reserve, me.wary ? static_cast<int>(me.fear * worstRent(i)) : 0);
    return std::min(static_cast<int>(bid * Board[sq].price), funds);
}

void Game::offer(int i, int sq) {
    if (limit(i, sq) >= Board[sq].price)
        buy(i, sq, Board[sq].price);
    else if (rules.auctions)
        auction(sq);
}

// An open auction ends one dollar above the second-highest limit. Ties go to a random bidder.
void Game::auction(int sq) {
    int winner = Bank, best = 0, second = 0, ties = 0;
    for (int i = 0; i < count; ++i) {
        if (players[i].out)
            continue;
        const int bid = limit(i, sq);
        if (bid > best) {
            second = best, best = bid, winner = i, ties = 1;
        } else if (bid == best && bid > 0) {
            second = best;
            if (rng.below(++ties) == 0)
                winner = i;
        } else {
            second = std::max(second, bid);
        }
    }
    if (winner != Bank)
        buy(winner, sq, std::min(best, second + 1));
}

void Game::buy(int i, int sq, int price) {
    if (players[i].cash < price)
        mortgageLoose(i, price, Board[sq].group);
    pay(i, price, Bank);
    transfer(sq, i);
}

// ---- building ----

void Game::setMortgage(int sq, bool on) {
    ++board;
    pawned[owner[sq]] += on - mortgaged[sq];
    mortgaged[sq] = on;
}

int Game::units(int g) const {
    int n = 0;
    for (int k = 0; k < GroupTable[g].size; ++k)
        n += houses[GroupTable[g].lots[k]];
    return n;
}

// Spreads the units evenly over the group, odd ones on the dearer streets, if the bank has the pieces.
bool Game::setUnits(int g, int units) {
    const Group& group = GroupTable[g];
    std::array<int, 4> level{};
    int needHouses = 0, needHotels = 0, freeHouses = houseStock, freeHotels = hotelStock;
    for (int k = 0; k < group.size; ++k) {
        level[k] = units / group.size + (k >= group.size - units % group.size);
        (level[k] == 5 ? needHotels : needHouses) += level[k] == 5 ? 1 : level[k];
        const int now = houses[group.lots[k]];
        (now == 5 ? freeHotels : freeHouses) += now == 5 ? 1 : now;
    }
    if (needHouses > freeHouses || needHotels > freeHotels)
        return false;
    for (int k = 0; k < group.size; ++k)
        houses[group.lots[k]] = static_cast<std::int8_t>(level[k]);
    ++board;
    houseStock = freeHouses - needHouses;
    hotelStock = freeHotels - needHotels;
    return true;
}

bool Game::roomToBuild(int g) const {
    return units(g) / GroupTable[g].size < 4 ? houseStock > 0 : hotelStock > 0;
}

void Game::manage(int i) {
    const Policy& me = *policy[i];
    Player& p = players[i];
    bool open = pawned[i]; // is there anything to spend money on?
    for (unsigned rest = sets[i]; rest && !open; rest &= rest - 1)
        open = houses[GroupTable[std::countr_zero(rest)].lots[0]] < me.buildCap && roomToBuild(std::countr_zero(rest));
    if (!open)
        return;

    const int keep = std::max(me.cushion, static_cast<int>(me.fear * worstRent(i)));
    auto redeem = [&](int sq) {
        const int cost = MortgageValue(sq) + Interest(sq);
        if (p.cash - cost < keep)
            return false;
        pay(i, cost, Bank);
        setMortgage(sq, false);
        return true;
    };

    // Complete groups first: they have to be clear before anything can be built.
    std::array<bool, StreetGroups> ready{};
    for (int g = StreetGroups - 1; g >= 0; --g) {
        if (!completes(i, g))
            continue;
        ready[g] = true;
        for (int k = 0; k < GroupTable[g].size; ++k)
            if (int sq = GroupTable[g].lots[k]; mortgaged[sq] && !redeem(sq))
                ready[g] = false;
    }

    // Then houses, one at a time, wherever a dollar adds the most rent.
    while (true) {
        int best = -1, bestUnits = 0;
        double bestGain = 0;
        for (int g = 0; g < StreetGroups; ++g) {
            if (!ready[g])
                continue;
            const Group& group = GroupTable[g];
            const int have = units(g);
            if (have >= me.buildCap * group.size)
                continue;
            const int sq = group.lots[group.size - 1 - have % group.size];
            const int level = have / group.size;
            // Judge the first two houses by the run up to three, where rent takes off.
            const int target = std::max(level + 1, 3);
            const double gain = static_cast<double>(Board[sq].rent[target] - Board[sq].rent[level])
                              / ((target - level) * group.house);
            if (gain > bestGain)
                bestGain = gain, best = g, bestUnits = have;
        }
        if (best < 0)
            break;
        const int cost = GroupTable[best].house;
        const bool early = bestUnits < 3 * GroupTable[best].size;
        const int funds = p.cash + (early && me.leverage ? looseValue(i) : 0);
        if (funds - cost < keep || !setUnits(best, bestUnits + 1)) {
            ready[best] = false;
            continue;
        }
        if (p.cash - cost < keep)
            mortgageLoose(i, keep + cost);
        pay(i, cost, Bank);
    }

    for (int g = Groups - 1; g >= 0; --g)
        for (int k = 0; k < GroupTable[g].size; ++k)
            if (int sq = GroupTable[g].lots[k]; owner[sq] == i && mortgaged[sq] && !redeem(sq))
                return;
}

// ---- raising money, and failing to ----

int Game::looseValue(int i) const {
    int value = 0;
    for (int sq = 0; sq < Squares; ++sq)
        if (owner[sq] == i && !mortgaged[sq]
            && !(Board[sq].group < StreetGroups && completes(i, Board[sq].group)))
            value += MortgageValue(sq);
    return value;
}

int Game::mortgageLoose(int i, int target, int last) {
    // Utilities, then streets from the cheapest, then railroads.
    constexpr std::array<int, Groups> order{Utilities, 0, 1, 2, 3, 4, 5, 6, 7, Rails};
    for (int turn = 0; turn <= Groups; ++turn) {
        const int g = turn < Groups ? order[turn] : last;
        if (g < 0 || (g == last && turn < Groups) || (g < StreetGroups && completes(i, g)))
            continue;
        for (int k = 0; k < GroupTable[g].size && players[i].cash < target; ++k)
            if (int sq = GroupTable[g].lots[k]; owner[sq] == i && !mortgaged[sq]) {
                setMortgage(sq, true);
                receive(i, MortgageValue(sq));
            }
    }
    return players[i].cash;
}

void Game::raise(int i, int target) {
    Player& p = players[i];
    if (mortgageLoose(i, target) >= target)
        return;
    auto mortgageBare = [&] {
        for (int g = 0; g < StreetGroups; ++g)
            if (completes(i, g) && units(g) == 0)
                for (int k = 0; k < GroupTable[g].size && p.cash < target; ++k)
                    if (int sq = GroupTable[g].lots[k]; !mortgaged[sq]) {
                        setMortgage(sq, true);
                        receive(i, MortgageValue(sq));
                    }
    };
    mortgageBare();
    while (p.cash < target) { // sell the house that gives up the least rent per dollar raised
        int from = -1, have = 0;
        double least = 1e9;
        for (int g = 0; g < StreetGroups; ++g) {
            const int n = completes(i, g) ? units(g) : 0;
            if (n == 0)
                continue;
            const Group& group = GroupTable[g];
            const int sq = group.lots[group.size - 1 - (n - 1) % group.size];
            const int level = houses[sq];
            const double loss = static_cast<double>(Board[sq].rent[level] - Board[sq].rent[level - 1]) / group.house;
            if (loss < least)
                least = loss, from = g, have = n;
        }
        if (from < 0)
            break;
        // With no houses in the bank a hotel cannot be broken up, so go down until the pieces exist.
        int left = have - 1;
        while (!setUnits(from, left))
            --left;
        receive(i, (have - left) * GroupTable[from].house / 2);
        mortgageBare();
    }
}

void Game::fee(int i, int amount) {
    pay(i, amount, Bank);
    if (rules.jackpot && !players[i].out)
        pot += amount;
}

int Game::worth(int i) const {
    int total = players[i].cash + looseValue(i);
    for (int g = 0; g < StreetGroups; ++g)
        if (completes(i, g)) {
            total += units(g) * GroupTable[g].house / 2;
            for (int k = 0; k < GroupTable[g].size; ++k)
                total += mortgaged[GroupTable[g].lots[k]] ? 0 : MortgageValue(GroupTable[g].lots[k]);
        }
    return total;
}

void Game::pay(int from, int amount, int to) {
    Player& p = players[from];
    if (p.cash < amount)
        raise(from, amount);
    if (p.cash < amount) {
        bankrupt(from, to);
        return;
    }
    p.cash -= amount;
    if (to == Bank)
        bankFlow -= amount;
    else
        players[to].cash += amount;
}

void Game::bankrupt(int i, int creditor) {
    // raise() has already sold every building and mortgaged every lot.
    Player& p = players[i];
    p.out = true;
    p.outRound = rounds;
    p.outSquare = players[current].pos;
    p.outTo = creditor;
    --alive;
    if (creditor == Bank) {
        bankFlow -= p.cash;
        if (p.passes & ChancePass)
            chance.putBack(Pass);
        if (p.passes & ChestPass)
            chest.putBack(Pass);
    } else {
        players[creditor].cash += p.cash;
        players[creditor].passes |= p.passes;
    }
    p.cash = p.passes = p.jail = 0;

    std::array<int, Lots> estate;
    int n = 0, interest = 0;
    for (int sq = 0; sq < Squares; ++sq)
        if (owner[sq] == i) {
            estate[n++] = sq;
            interest += Interest(sq);
            transfer(sq, creditor);
            if (creditor == Bank)
                mortgaged[sq] = false;
        }
    if (over())
        return;
    if (creditor != Bank)
        pay(creditor, interest, Bank);
    else if (rules.auctions)
        for (int k = 0; k < n; ++k)
            auction(estate[k]);
}
