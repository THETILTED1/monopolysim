// The strategies under test. Each differs from "buyall" in one respect, so that its effect can be read off.
#pragma once

#include "game.h"

#include <string_view>

struct Strategy {
    std::string_view name;
    std::string_view about;
    Policy policy;
};

using Taste = std::array<double, Groups>;

// Cornell's players (Friedman et al. 2009): a reserve of $200 or the worst rent, no bidding, no trading.
constexpr Policy Cornell{.reserve = 200, .cushion = 200, .fear = 1.0, .wary = true, .bidComplete = 1.0, .bidDeny = 1.0,
                         .leverage = false, .jailFear = 0};

inline constexpr std::array Strategies{
    Strategy{"buyall", "buys everything it can pay for, to the last dollar", {}},
    // Buying
    Strategy{"pawnall", "mortgages what it has to buy even more", {.pawnToBuy = true}},
    Strategy{"keep200", "never drops below $200 to buy", {.reserve = 200}},
    Strategy{"keep500", "never drops below $500 to buy", {.reserve = 500}},
    Strategy{"nothing", "buys nothing at all", {.bidPlain = 0, .bidComplete = 0, .bidDeny = 0}},
    Strategy{"cheap", "brown to orange and the railroads", {.taste = Taste{1, 1, 1, 1, 0, 0, 0, 0, 1, 0}}},
    Strategy{"dear", "red to dark blue and the railroads", {.taste = Taste{0, 0, 0, 0, 1, 1, 1, 1, 1, 0}}},
    Strategy{"hot", "pink, orange, red and the railroads", {.taste = Taste{0, 0, 1, 1, 1, 0, 0, 0, 1, 0}}},
    Strategy{"norails", "leaves out the railroads", {.taste = Taste{1, 1, 1, 1, 1, 1, 1, 1, 0, 1}}},
    Strategy{"noutils", "leaves out the utilities", {.taste = Taste{1, 1, 1, 1, 1, 1, 1, 1, 1, 0}}},
    // Bidding
    Strategy{"sniper", "never pays list, bids up to 70% at auction", {.bidPlain = 0.7}},
    Strategy{"bid150", "bids up to 150% of list", {.bidPlain = 1.5}},
    Strategy{"bid250", "bids up to 250% of list", {.bidPlain = 2.5}},
    Strategy{"noblock", "pays no premium to block a group", {.bidDeny = 1.0}},
    Strategy{"block", "pays up to 500% to block a group", {.bidDeny = 5.0}},
    // Building and borrowing
    Strategy{"nobuild", "never builds", {.buildCap = 0}},
    Strategy{"three", "stops at three houses", {.buildCap = 3}},
    Strategy{"four", "stops at four houses, to starve the bank", {.buildCap = 4}},
    Strategy{"cushion500", "keeps $500 when building", {.cushion = 500}},
    Strategy{"cushion0", "builds to the last dollar", {.cushion = 0, .fear = 0}},
    Strategy{"nopawn", "never mortgages by choice", {.leverage = false}},
    // Jail
    Strategy{"leave", "always pays to leave jail", {.jailFear = 1 << 30}},
    Strategy{"sit", "never pays to leave jail", {.jailFear = 0}},
    Strategy{"cornell", "the 2009 study's players", Cornell},
};
