// The US board: squares, prices and rents, as printed since the 2008 edition.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

enum class Kind : std::uint8_t { Nothing, Street, Rail, Utility, Chance, Chest, Tax, GoToJail };

constexpr int Squares = 40, Groups = 10, StreetGroups = 8, Rails = 8, Utilities = 9;
constexpr int JailSquare = 10, ParkingSquare = 20, Fine = 50;

struct Square {
    std::string_view name;
    Kind kind = Kind::Nothing;
    int group = -1;
    int price = 0; // the amount due, on a tax square
    int house = 0;
    std::array<int, 6> rent{}; // bare, one to four houses, hotel
};

constexpr std::array<Square, Squares> Board{{
    {"Go"},
    {"Mediterranean Avenue", Kind::Street, 0, 60, 50, {2, 10, 30, 90, 160, 250}},
    {"Community Chest", Kind::Chest},
    {"Baltic Avenue", Kind::Street, 0, 60, 50, {4, 20, 60, 180, 320, 450}},
    {"Income Tax", Kind::Tax, -1, 200},
    {"Reading Railroad", Kind::Rail, Rails, 200},
    {"Oriental Avenue", Kind::Street, 1, 100, 50, {6, 30, 90, 270, 400, 550}},
    {"Chance", Kind::Chance},
    {"Vermont Avenue", Kind::Street, 1, 100, 50, {6, 30, 90, 270, 400, 550}},
    {"Connecticut Avenue", Kind::Street, 1, 120, 50, {8, 40, 100, 300, 450, 600}},
    {"Jail"},
    {"St. Charles Place", Kind::Street, 2, 140, 100, {10, 50, 150, 450, 625, 750}},
    {"Electric Company", Kind::Utility, Utilities, 150},
    {"States Avenue", Kind::Street, 2, 140, 100, {10, 50, 150, 450, 625, 750}},
    {"Virginia Avenue", Kind::Street, 2, 160, 100, {12, 60, 180, 500, 700, 900}},
    {"Pennsylvania Railroad", Kind::Rail, Rails, 200},
    {"St. James Place", Kind::Street, 3, 180, 100, {14, 70, 200, 550, 750, 950}},
    {"Community Chest", Kind::Chest},
    {"Tennessee Avenue", Kind::Street, 3, 180, 100, {14, 70, 200, 550, 750, 950}},
    {"New York Avenue", Kind::Street, 3, 200, 100, {16, 80, 220, 600, 800, 1000}},
    {"Free Parking"},
    {"Kentucky Avenue", Kind::Street, 4, 220, 150, {18, 90, 250, 700, 875, 1050}},
    {"Chance", Kind::Chance},
    {"Indiana Avenue", Kind::Street, 4, 220, 150, {18, 90, 250, 700, 875, 1050}},
    {"Illinois Avenue", Kind::Street, 4, 240, 150, {20, 100, 300, 750, 925, 1100}},
    {"B&O Railroad", Kind::Rail, Rails, 200},
    {"Atlantic Avenue", Kind::Street, 5, 260, 150, {22, 110, 330, 800, 975, 1150}},
    {"Ventnor Avenue", Kind::Street, 5, 260, 150, {22, 110, 330, 800, 975, 1150}},
    {"Water Works", Kind::Utility, Utilities, 150},
    {"Marvin Gardens", Kind::Street, 5, 280, 150, {24, 120, 360, 850, 1025, 1200}},
    {"Go To Jail", Kind::GoToJail},
    {"Pacific Avenue", Kind::Street, 6, 300, 200, {26, 130, 390, 900, 1100, 1275}},
    {"North Carolina Avenue", Kind::Street, 6, 300, 200, {26, 130, 390, 900, 1100, 1275}},
    {"Community Chest", Kind::Chest},
    {"Pennsylvania Avenue", Kind::Street, 6, 320, 200, {28, 150, 450, 1000, 1200, 1400}},
    {"Short Line", Kind::Rail, Rails, 200},
    {"Chance", Kind::Chance},
    {"Park Place", Kind::Street, 7, 350, 200, {35, 175, 500, 1100, 1300, 1500}},
    {"Luxury Tax", Kind::Tax, -1, 100},
    {"Boardwalk", Kind::Street, 7, 400, 200, {50, 200, 600, 1400, 1700, 2000}},
}};

struct Group {
    int size = 0;
    int house = 0;
    std::array<int, 4> lots{}; // in board order, so the dearest street is last
};

constexpr std::array<std::string_view, Groups> GroupNames{"brown", "light blue", "pink",      "orange",  "red",
                                                         "yellow", "green",     "dark blue", "railroads", "utilities"};

constexpr std::array<Group, Groups> GroupTable = [] {
    std::array<Group, Groups> table{};
    for (int sq = 0; sq < Squares; ++sq)
        if (int g = Board[sq].group; g >= 0) {
            table[g].lots[table[g].size++] = sq;
            table[g].house = Board[sq].house;
        }
    return table;
}();

constexpr int Lots = [] {
    int lots = 0;
    for (const Group& g : GroupTable)
        lots += g.size;
    return lots;
}();
static_assert(Lots == 28);

constexpr int MortgageValue(int sq) { return Board[sq].price / 2; }
constexpr int Interest(int sq) { return (MortgageValue(sq) + 9) / 10; } // 10%, rounded up

// How often a roll ends on each square, by simulation over eight million turns, for players who leave jail
// at once; and how many rolls a turn has on average.
constexpr std::array<double, Squares> Landing{
    0.0312, 0.0213, 0.0188, 0.0216, 0.0232, 0.0297, 0.0227, 0.0085, 0.0232, 0.0230, 0.0623, 0.0270, 0.0260, 0.0238,
    0.0246, 0.0292, 0.0278, 0.0261, 0.0294, 0.0308, 0.0288, 0.0284, 0.0104, 0.0274, 0.0321, 0.0307, 0.0269, 0.0269,
    0.0281, 0.0258, 0.0000, 0.0267, 0.0264, 0.0237, 0.0251, 0.0242, 0.0084, 0.0218, 0.0218, 0.0263};
constexpr double RollsPerTurn = 1.187;
