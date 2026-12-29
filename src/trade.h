// What counts as a trade.
//
// A trade is an immediate, simultaneous exchange of title deeds and cash that every party agrees to. A
// lot can change hands only while its color group carries no buildings; mortgaged lots go with their
// mortgage, and the new owner pays the bank 10% at once. Loans, rent immunity, options, promises and
// agreements not to bid are not trades: the rulebook bans the first and describes none of the others.
//
// A party agrees only if the trade raises its own expected share of the win, so gifts and kingmaking are
// out as well. (Get Out of Jail Free cards may be traded too, but are never worth more than the $50 fine.)
#pragma once

#include "game.h"

#include <string_view>
#include <vector>

// Each market from Sales to Threeway allows everything the one before it does.
enum class Market {
    None,     // nobody trades
    Thumb,    // kitchen-table habit: two players swap whenever it completes a color group for both
    Sales,    // the lots that complete a buyer's group, for cash: the rulebook's literal wording
    Swaps,    // lots for lots, completing a group on each side, with cash to even it out
    Bundles,  // up to three groups either way, railroads and utilities thrown in
    Threeway, // three players at once: more than the rulebook describes, but the only way here to put
              // together a group that three players share
};
// Every deal completes a group for someone. Not tried: buying single lots now to complete a group later, and
// selling a group that is already complete.
constexpr std::array<std::string_view, 6> MarketNames{"none", "thumb", "sales", "swaps", "bundles", "threeway"};

struct TradeRules {
    Market market = Market::Swaps;
    int screen = 40;        // playouts that thin out the candidate deals
    int confirm = 400;      // fresh playouts for the finalists
    int finalists = 6;
    int horizon = 3000;     // rounds per playout, after which the survivors split the game; a playout from
                            // round 300 gets twice as many, from round 600 three times, and so on. It has
                            // to be long: a seller who will be ruined last must not look like a survivor,
                            // and the more salaries have piled up, the longer ruin takes
    int cashSteps = 4;      // cash offers are multiples of this part of the payer's cash
    double drawValue = 1.0; // what the split is worth: 1 shares the win, 0 makes a draw a loss
    double sigmas = 2.0;    // how sure each party must be that it gains, in standard errors
    bool anticipate = false; // expect the other players to go on swapping by rule of thumb
    unsigned traders = ~0u; // one bit per seat willing to trade at all
};

struct Deal {
    std::array<int, 3> party{-1, -1, -1};
    std::array<int, 3> pays{};           // net cash, negative to receive; sums to zero
    std::array<std::int8_t, Groups> to;  // who gets every lot of a group the parties hold, or -1

    Deal() { to.fill(-1); }
    bool includes(int i) const { return party[0] == i || party[1] == i || party[2] == i; }
};

using Chances = std::array<float, MaxPlayers>; // each seat's expected share of the win

struct Struck {
    int round = 0;
    Deal deal;
    Chances before{}, after{}; // as the playouts saw them
};

void Apply(Game& game, const Deal& deal);

// Strikes the best deal that raises every party's chances, over and over until none is left.
void Trade(Game& game, const TradeRules& rules, Rng& rng, std::vector<Struck>& struck);

// Plays to the end or to `limit` rounds, reopening the market whenever a title deed has changed hands,
// and now and then besides, as cash builds up.
std::vector<Struck> PlayWithTrades(Game& game, const TradeRules& rules, int limit, std::uint64_t seed);
