// Sanity checks on the engine: the books balance, the pieces add up, and the dice land where theory says.
#include "trade.h"

#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace {

void Expect(bool ok, const char* what, std::uint64_t seed) {
    if (!ok) {
        std::printf("FAILED: %s (seed %llu)\n", what, static_cast<unsigned long long>(seed));
        std::exit(1);
    }
}

void ExpectConsistent(const Game& game, std::uint64_t seed) {
    long cash = 0;
    int houses = 0, hotels = 0, unsold = 0, alive = 0;
    std::array<std::array<int, Groups>, MaxPlayers> held{};
    std::array<int, MaxPlayers> pawned{};
    for (int i = 0; i < game.count; ++i) {
        cash += game.players[i].cash;
        alive += !game.players[i].out;
        Expect(game.players[i].cash >= 0, "cash is never negative", seed);
    }
    for (int sq = 0; sq < Squares; ++sq) {
        const int g = Board[sq].group;
        if (g < 0)
            continue;
        (game.houses[sq] == 5 ? hotels : houses) += game.houses[sq] == 5 ? 1 : game.houses[sq];
        if (game.owner[sq] == Bank) {
            ++unsold;
            Expect(!game.mortgaged[sq], "the bank holds no mortgaged lots", seed);
        } else {
            ++held[game.owner[sq]][g];
            pawned[game.owner[sq]] += game.mortgaged[sq];
            Expect(!game.players[game.owner[sq]].out, "the bankrupt own nothing", seed);
        }
        if (game.houses[sq])
            for (int k = 0; k < GroupTable[g].size; ++k) {
                const int other = GroupTable[g].lots[k];
                Expect(game.owner[other] == game.owner[sq], "houses stand on complete groups", seed);
                Expect(!game.mortgaged[other], "houses stand on unmortgaged groups", seed);
                Expect(std::abs(game.houses[other] - game.houses[sq]) <= 1, "houses are even", seed);
            }
    }
    Expect(cash == 1500L * game.count + game.bankFlow, "money comes only from the bank", seed);
    Expect(houses + game.houseStock == 32 && hotels + game.hotelStock == 12, "32 houses, 12 hotels", seed);
    Expect(unsold == game.unsold && alive == game.alive, "running counts are right", seed);
    for (int i = 0; i < game.count; ++i) {
        Expect(pawned[i] == game.pawned[i], "mortgages are counted", seed);
        for (int g = 0; g < Groups; ++g) {
            Expect(held[i][g] == game.held[i][g], "holdings are right", seed);
            Expect(g >= StreetGroups || (game.sets[i] >> g & 1) == (held[i][g] == GroupTable[g].size), "sets are right", seed);
        }
    }
}

// Every invariant after every turn, over a quarter of the seeds.
void CheckBooks(std::uint64_t part) {
    Policy plain, hoarder;
    hoarder.buildCap = 4;
    hoarder.cushion = 0;
    for (std::uint64_t seed = part; seed < 2000; seed += 4) {
        const int count = 2 + static_cast<int>(seed / 4 % 7);
        std::vector<const Policy*> seats;
        for (int i = 0; i < count; ++i)
            seats.push_back(i % 2 ? &plain : &hoarder);
        Game game(seats, {}, seed);
        while (!game.over() && game.rounds < 300) {
            game.playTurn();
            ExpectConsistent(game, seed);
        }
    }
}

// Every market leaves the books in order, house rules included. In a two-player game one side's gain is the
// other's loss, so no trade can suit both. Trade() takes that shortcut when a draw is worth exactly a split;
// a hair less makes it look at every deal and find none.
void CheckTrades(std::uint64_t part) {
    const Policy plain;
    for (std::uint64_t seed = part; seed < 60; seed += 10) {
        const int count = 2 + static_cast<int>((seed / 10 + part) % 4);
        const std::vector<const Policy*> seats(count, &plain);
        Game game(seats, {.jackpot = seed % 8 < 4}, seed);
        const TradeRules quick{.market = static_cast<Market>(1 + part % 5), .screen = 12, .confirm = 60,
                               .finalists = 3, .horizon = 60, .drawValue = 0.9999, .anticipate = part >= 5};
        std::vector<Struck> struck;
        for (int limit = 5; limit <= 50 && !game.over(); limit += 5) {
            const std::vector<Struck> more = PlayWithTrades(game, quick, limit, seed + limit);
            struck.insert(struck.end(), more.begin(), more.end());
            ExpectConsistent(game, seed);
        }
        Expect(count > 2 || quick.market == Market::Thumb || struck.empty(), "two rational players never trade", seed);
        for (const Struck& s : struck) {
            Expect(s.deal.pays[0] + s.deal.pays[1] + s.deal.pays[2] == 0, "cash in a deal adds up", seed);
            for (int i : s.deal.party)
                Expect(i < 0 || quick.market == Market::Thumb || s.after[i] > s.before[i], "every party gains", seed);
        }
    }
}

// Long-run landing frequencies for players who leave jail at once, against Stewart's Markov chain in
// Scientific American (1996): Illinois Avenue 3.18%, B&O Railroad 3.06%.
void CheckDice() {
    Policy impatient;
    impatient.jailFear = 1 << 30;
    impatient.bidPlain = impatient.bidComplete = impatient.bidDeny = 0; // no property, no bankruptcy
    const std::vector<const Policy*> seats(2, &impatient);
    std::array<long, Squares> visits{};
    long rolls = 0;
    for (std::uint64_t seed = 0; seed < 200; ++seed) {
        Game game(seats, {}, seed);
        game.visits = &visits;
        game.playUntil(10000);
    }
    for (long v : visits)
        rolls += v;
    for (int sq : {10, 24, 0, 19, 25, 5, 18, 39, 1})
        std::printf("%-22s %.2f%%\n", Board[sq].name.data(), 100.0 * visits[sq] / rolls);
    Expect(std::abs(100.0 * visits[24] / rolls - 3.18) < 0.05, "Illinois Avenue is landed on as often as it should be", 0);
    Expect(std::abs(100.0 * visits[25] / rolls - 3.06) < 0.05, "B&O Railroad is landed on as often as it should be", 0);
}

// Playouts stop at settled() and call it a draw. Such games must really go on for good, with monopolies on
// the board or without.
void CheckSettled(std::uint64_t part) {
    const Policy plain;
    std::array<int, 2> settled{}, decided{};
    for (std::uint64_t seed = part; seed < 20000; seed += 4) {
        const std::vector<const Policy*> seats(2 + seed / 4 % 7, &plain);
        Game game(seats, {}, seed);
        // Kitchen-table trading puts monopolies on the board.
        const TradeRules trade{.market = seed % 8 < 4 ? Market::Thumb : Market::None};
        while (!game.over() && !game.settled() && game.rounds < 1000)
            PlayWithTrades(game, trade, game.rounds + 8, seed);
        if (game.over() || !game.settled())
            continue;
        const bool monopoly = game.monopoly;
        ++settled[monopoly];
        game.playUntil(game.rounds + 5000);
        decided[monopoly] += game.over();
    }
    for (int m : {0, 1}) {
        std::printf("%s monopolies: %d of %d settled games were decided after all\n", m ? "with" : "without", decided[m], settled[m]);
        Expect(settled[m] > 50 && decided[m] <= 2 + settled[m] / 100, "settled games stay drawn", 0);
    }
}

} // namespace

int main(int argc, char** argv) {
    const std::string_view what = argc > 1 ? argv[1] : "";
    const std::uint64_t part = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 0;
    if (what == "books")
        CheckBooks(part);
    else if (what == "trades")
        CheckTrades(part);
    else if (what == "settled")
        CheckSettled(part);
    else if (what == "dice")
        CheckDice();
    else
        return 2;
}
