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
    hoarder.reserve = 0;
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

// In a two-player game one side's gain is the other's loss, so no trade can suit both. Trade() takes that
// shortcut when a draw is worth exactly a split; a hair less makes it look at every deal and find none.
void CheckTrades(std::uint64_t part) {
    const Policy plain;
    const TradeRules quick{.screen = 20, .confirm = 100, .finalists = 4, .horizon = 100, .drawValue = 0.9999};
    for (std::uint64_t seed = part; seed < 40; seed += 4) {
        const int count = 2 + static_cast<int>(seed / 4 % 4);
        const std::vector<const Policy*> seats(count, &plain);
        Game game(seats, {}, seed);
        const int struck = PlayWithTrades(game, quick, 60, seed);
        ExpectConsistent(game, seed);
        Expect(count > 2 || struck == 0, "two players never trade", seed);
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

// Playouts stop at settled() and call it a draw. Such games must really go on for good.
void CheckSettled() {
    const Policy plain;
    int settled = 0, decided = 0;
    for (std::uint64_t seed = 0; seed < 2000; ++seed) {
        const std::vector<const Policy*> seats(2 + seed % 5, &plain);
        Game game(seats, {}, seed);
        while (!game.over() && !game.settled() && game.rounds < 300)
            game.playUntil(game.rounds + 1);
        if (!game.settled())
            continue;
        ++settled;
        game.playUntil(2000);
        decided += game.over();
    }
    std::printf("%d of %d settled games were decided after all\n", decided, settled);
    Expect(settled > 500 && decided * 200 < settled, "settled games stay drawn", 0);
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
        CheckSettled();
    else if (what == "dice")
        CheckDice();
    else
        return 2;
}
