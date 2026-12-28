// Trades the rulebook allows: unimproved lots and cash change hands in one private transaction. No
// loans, rent immunity, promises or side agreements.
#pragma once

#include "game.h"

struct TradeRules {
    int screen = 40;        // playouts that thin out the candidate deals
    int confirm = 400;      // fresh playouts for the finalists
    int finalists = 6;
    int horizon = 300;      // rounds per playout, after which the survivors split the game
    double drawValue = 1.0; // what the split is worth: 1 shares the win, 0 makes a draw a loss
    unsigned traders = ~0u; // one bit per seat willing to trade at all
};

struct Deal {
    int a = 0, b = 0;
    int toA = -1, toB = -1; // the color group each side completes, or -1
    int cash = 0;           // from a to b, negative the other way
};

void Apply(Game& game, const Deal& deal);

// Strikes the best deal that raises both parties' chances, over and over until none is left. Returns how
// many were struck.
int Trade(Game& game, const TradeRules& rules, Rng& rng);

// Plays to the end or to `limit` rounds, reopening the market whenever a title deed has changed hands,
// and now and then besides, as cash builds up. Returns how many trades were struck.
int PlayWithTrades(Game& game, const TradeRules& rules, int limit, std::uint64_t seed);
