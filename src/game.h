// One game of Monopoly: the full state, the rules, and the players' decisions.
#pragma once

#include "board.h"

#include <array>
#include <cstdint>
#include <span>

constexpr int MaxPlayers = 8, Bank = -1;

struct Rng {
    std::uint64_t state;

    std::uint64_t next() { // SplitMix64
        std::uint64_t z = state += 0x9e3779b97f4a7c15;
        z = (z ^ z >> 30) * 0xbf58476d1ce4e5b9;
        z = (z ^ z >> 27) * 0x94d049bb133111eb;
        return z ^ z >> 31;
    }
    int below(int n) { return static_cast<int>((next() >> 32) * static_cast<std::uint64_t>(n) >> 32); }
    double unit() { return static_cast<double>(next() >> 11) * 0x1p-53; }
};

// How a player decides. Bids are multiples of the printed price.
struct Policy {
    int reserve = 100;        // cash kept back when buying plain lots or building
    double fear = 0.25;       // plus this share of the worst rent an opponent can charge
    double bidPlain = 1.0;    // for a lot that completes nobody's color group
    double bidComplete = 3.0; // for the last lot of my own group
    double bidDeny = 2.0;     // for the last lot of an opponent's group
    int buildCap = 5;         // 5 builds hotels, 4 sits on the houses
    bool leverage = true;     // mortgage loose lots to complete, deny or build
    int jailFear = 300;       // once all is sold, sit in jail if the worst rent reaches this; 0 never pays
};

struct Rules {
    bool extraRolls = true; // doubles roll again, three in a row go to jail
    bool auctions = true;   // a declined lot goes under the hammer
};

struct Player {
    int cash = 1500;
    int pos = 0;
    int jail = 0;   // rolls left before the fine is forced, 0 when free
    int passes = 0; // Get Out of Jail Free cards held, one bit per deck
    bool out = false;
};

struct Deck {
    std::array<std::int8_t, 16> cards;
    int top = 0, size = 16;

    void shuffle(Rng& rng);
    int draw(int pass);         // the pass leaves the deck, the rest go to the bottom
    void putBack(int card) { cards[(top + size++) % 16] = static_cast<std::int8_t>(card); }
};

class Game {
public:
    Game(std::span<const Policy* const> seats, Rules rules, std::uint64_t seed);

    void playTurn();          // the current player's whole turn, then passes the dice
    void playUntil(int limit); // until someone has won, or `limit` rounds have been played
    void reseed(std::uint64_t seed); // new dice and card order, for playing on from here

    bool over() const { return alive == 1; }
    bool settled() const; // no lots left, no color group complete, everyone solvent: a draw in all but name
    double share(int i) const { return players[i].out ? 0.0 : 1.0 / alive; } // a draw is split

    bool completes(int i, int g) const { return held[i][g] == GroupTable[g].size; }
    int rent(int sq, int dice) const;
    int worstRent(int i) const; // the most one landing could cost player i

    void transfer(int sq, int to); // a title deed changes hands, mortgage and all
    void pay(int from, int amount, int to);
    void manage(int i);            // lift mortgages and build, as far as the policy likes

    std::array<Player, MaxPlayers> players{};
    int count, alive;
    int current = 0, rounds = 0;
    int unsold = Lots;
    int deals = 0; // bumped whenever a title deed changes hands
    bool monopoly = false; // has anyone ever completed a street group?
    std::array<std::int8_t, Squares> owner;
    std::array<std::int8_t, Squares> houses{}; // 5 is a hotel
    std::array<bool, Squares> mortgaged{};
    std::array<std::array<std::int8_t, Groups>, MaxPlayers> held{};
    std::array<std::int8_t, MaxPlayers> pawned{}; // mortgaged lots held
    std::array<std::uint8_t, MaxPlayers> sets{};  // complete street groups, one bit each
    int houseStock = 32, hotelStock = 12;
    long bankFlow = 0; // net cash the bank has paid out, for the books to balance
    std::array<long, Squares>* visits = nullptr; // where each roll ends up, if anyone is counting

private:
    int die() { return rng.below(6) + 1; }
    void receive(int i, int amount) { players[i].cash += amount, bankFlow += amount; }
    void moveBy(int i, int steps);
    void advanceTo(int i, int sq);
    void sendToJail(int i);
    bool wantsOut(int i) const;
    void land(int i, int dice, int factor = 1);
    void drawChance(int i, int dice);
    void drawChest(int i);
    void repairs(int i, int perHouse, int perHotel);

    int limit(int i, int sq) const; // the most player i would give for a lot from the bank
    void offer(int i, int sq);
    void auction(int sq);
    void buy(int i, int sq, int price);

    void tally(int i, int sq, int by); // keep held, pawned and sets in step
    void setMortgage(int sq, bool on);
    int units(int g) const; // houses on a color group, a hotel counting as five
    bool setUnits(int g, int units);
    int mortgageLoose(int i, int target); // mortgage lots outside complete groups
    int looseValue(int i) const;
    void raise(int i, int target);
    void bankrupt(int i, int creditor);

    std::array<const Policy*, MaxPlayers> policy{};
    Rules rules;
    Rng rng;
    Deck chance, chest;
};
