// Runs one experiment cell and prints one line of CSV about it; experiments.py strings the cells together.
#include "strategies.h"
#include "trade.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

template <typename Body>
void ParallelFor(int n, Body body) {
    std::atomic<int> next = 0;
    std::vector<std::jthread> pool;
    const int threads = std::max(1, static_cast<int>(std::thread::hardware_concurrency()) - 2);
    for (int t = 0; t < threads; ++t)
        pool.emplace_back([&] {
            for (int k; (k = next++) < n;)
                body(k);
        });
}

std::uint64_t Seed(std::uint64_t run, std::uint64_t k) { return Rng{run * 0x2545f4914f6cdd1d + k}.next(); }

// ---- policies as text: a strategy's name, or its numbers separated by colons ----

std::string Describe(const Policy& p) {
    char text[256];
    int n = std::snprintf(text, sizeof text, "%d:%d:%.3f:%.3f:%.3f:%.3f", p.reserve, p.cushion, p.fear, p.bidPlain,
                          p.bidComplete, p.bidDeny);
    for (double t : p.taste)
        n += std::snprintf(text + n, sizeof text - n, ":%.2f", t);
    std::snprintf(text + n, sizeof text - n, ":%d:%d:%d:%d:%d", p.buildCap, p.leverage, p.pawnToBuy, p.jailFear, p.wary);
    return text;
}

std::optional<Policy> PolicyNamed(const std::string& name) {
    for (const Strategy& s : Strategies)
        if (s.name == name)
            return s.policy;
    std::vector<double> v;
    std::stringstream in(name);
    for (std::string part; std::getline(in, part, ':');)
        v.push_back(std::atof(part.c_str()));
    if (v.size() != 21)
        return std::nullopt;
    Policy p{.reserve = static_cast<int>(v[0]), .cushion = static_cast<int>(v[1]), .fear = v[2], .bidPlain = v[3],
             .bidComplete = v[4], .bidDeny = v[5]};
    std::copy_n(v.begin() + 6, Groups, p.taste.begin());
    p.buildCap = static_cast<int>(v[16]), p.leverage = v[17] != 0, p.pawnToBuy = v[18] != 0;
    p.jailFear = static_cast<int>(v[19]), p.wary = v[20] != 0;
    return p;
}

// ---- options ----

struct Options {
    std::map<std::string, std::string> given;

    std::string text(const std::string& key, const std::string& fallback) {
        auto it = given.find(key);
        if (it == given.end())
            return fallback;
        std::string value = it->second;
        given.erase(it);
        return value;
    }
    double number(const std::string& key, double fallback) {
        const std::string value = text(key, "");
        return value.empty() ? fallback : std::atof(value.c_str());
    }
    int whole(const std::string& key, int fallback) { return static_cast<int>(number(key, fallback)); }
};

[[noreturn]] void Fail(const std::string& why) {
    std::fprintf(stderr, "monopolysim: %s\n", why.c_str());
    std::exit(2);
}

Policy WantPolicy(const std::string& name) {
    if (auto p = PolicyNamed(name))
        return *p;
    Fail("no strategy called " + name);
}

Market WantMarket(const std::string& name) {
    for (std::size_t m = 0; m < MarketNames.size(); ++m)
        if (MarketNames[m] == name)
            return static_cast<Market>(m);
    Fail("no market called " + name);
}

// `some` of `count` seats, spread out, and moved round one place from game to game.
unsigned SeatMask(int count, int some, int game) {
    unsigned mask = 0;
    for (int t = 0; t < some; ++t)
        mask |= 1u << (game + t * count / some) % count;
    return mask;
}

// ---- play ----

struct Result {
    int rounds = 0, alive = 0, trades = 0;
    double rival = 0; // mean share of the win over the rival's seats
    double won = 0;   // the same, counting a draw as nothing
    std::string row, deals;
};

std::string RowOf(const Game& game, int k, unsigned rivals, const std::vector<Struck>& struck) {
    std::string row = std::to_string(k) + ',' + std::to_string(game.rounds) + ',' + std::to_string(game.alive) + ','
                    + std::to_string(rivals) + ',' + std::to_string(struck.size()) + ','
                    + std::to_string(struck.empty() ? -1 : struck.front().round);
    auto column = [&](auto field) {
        row += ',';
        for (int i = 0; i < game.count; ++i)
            row += (i ? "|" : "") + std::to_string(field(i));
    };
    column([&](int i) { return game.players[i].outRound; });
    column([&](int i) { return game.players[i].outSquare; });
    column([&](int i) { return game.players[i].outTo; });
    column([&](int i) { return game.players[i].firstSet; });
    column([&](int i) { return game.players[i].firstSetRound; });
    column([&](int i) { return game.worth(i); });
    return row + '\n';
}

std::string DealRows(const Game& game, int k, const std::vector<Struck>& struck) {
    std::string rows;
    for (const Struck& s : struck) {
        std::string line = std::to_string(k) + ',' + std::to_string(s.round);
        auto column = [&](int n, auto field) {
            line += ',';
            for (int i = 0; i < n; ++i)
                line += (i ? "|" : "") + field(i);
        };
        auto share = [](float x) {
            char text[16];
            std::snprintf(text, sizeof text, "%.4f", x);
            return std::string(text);
        };
        column(3, [&](int p) { return std::to_string(s.deal.party[p]); });
        column(3, [&](int p) { return std::to_string(s.deal.pays[p]); });
        column(Groups, [&](int g) { return std::to_string(s.deal.to[g]); });
        column(game.count, [&](int i) { return share(s.before[i]); });
        column(game.count, [&](int i) { return share(s.after[i]); });
        column(game.count, [&](int i) { return share(static_cast<float>(game.share(i))); });
        rows += line + '\n';
    }
    return rows;
}

void Play(Options o) {
    const int count = o.whole("players", 4), games = o.whole("games", 1000);
    if (count < 2 || count > MaxPlayers)
        Fail("two to eight players");
    const std::string marketName = o.text("market", "none"), baseName = o.text("base", "buyall");
    const std::string rivalName = o.text("rival", baseName), out = o.text("out", "");
    const Policy base = WantPolicy(baseName), rival = WantPolicy(rivalName);
    const int rivals = o.whole("seats", rivalName == baseName ? 0 : count / 2);
    const int traders = o.whole("traders", count);
    TradeRules trade;
    trade.market = WantMarket(marketName);
    trade.screen = o.whole("screen", trade.screen);
    trade.confirm = o.whole("confirm", trade.confirm);
    trade.horizon = o.whole("horizon", trade.horizon);
    trade.sigmas = o.number("sigmas", trade.sigmas);
    trade.cashSteps = o.whole("steps", trade.cashSteps);
    trade.finalists = o.whole("finalists", trade.finalists);
    trade.drawValue = o.number("draw", trade.drawValue);
    trade.anticipate = o.whole("anticipate", 0);
    const int limit = o.whole("limit", 2000), seed = o.whole("seed", 1);
    const Rules rules{.extraRolls = o.whole("extra", 1) != 0, .auctions = o.whole("auctions", 1) != 0,
                      .salary = o.whole("salary", 200), .startCash = o.whole("cash", 1500),
                      .jackpot = o.whole("jackpot", 0) != 0};
    const std::string tag = o.text("tag", "");
    if (!o.given.empty())
        Fail("unknown option " + o.given.begin()->first);

    std::vector<Result> results(games);
    ParallelFor(games, [&](int k) {
        const unsigned challengers = SeatMask(count, rivals, k);
        std::array<const Policy*, MaxPlayers> seats{};
        for (int i = 0; i < count; ++i)
            seats[i] = challengers >> i & 1 ? &rival : &base;
        Game game(std::span(seats).first(count), rules, Seed(seed, k));
        TradeRules mine = trade;
        mine.traders = traders == count ? ~0u : SeatMask(count, traders, k);
        const std::vector<Struck> struck = PlayWithTrades(game, mine, limit, Seed(1000 + seed, k));
        Result& r = results[k];
        r.rounds = game.rounds, r.alive = game.alive, r.trades = static_cast<int>(struck.size());
        // With only some seats trading, the traders are the ones to watch.
        const unsigned watched = rivals ? challengers : traders < count ? mine.traders : 0;
        for (int i = 0; i < count; ++i)
            if (watched >> i & 1)
                r.rival += game.share(i) / std::popcount(watched);
        r.won = game.over() ? r.rival : 0;
        if (!out.empty()) {
            r.row = RowOf(game, k, watched, struck);
            if (trade.market > Market::Thumb)
                r.deals = DealRows(game, k, struck);
        }
    });

    if (!out.empty()) {
        std::ofstream rows(out + ".games.csv"), deals(out + ".deals.csv");
        rows << "game,rounds,alive,watched,trades,first_trade,out_round,out_square,out_to,first_set,first_set_round,worth\n";
        deals << "game,round,parties,pays,to,before,after,final\n";
        for (const Result& r : results)
            rows << r.row, deals << r.deals;
    }

    const double n = games;
    double share = 0, squares = 0, swaps = 0, won = 0;
    std::vector<int> length;
    for (const Result& r : results) {
        share += r.rival / n, squares += r.rival * r.rival / n, swaps += r.trades / n, won += r.won / n;
        length.push_back(r.alive > 1 ? limit : r.rounds);
    }
    std::ranges::sort(length);
    const double draws = std::ranges::count_if(results, [](const Result& r) { return r.alive > 1; }) / n;
    const double after100 = std::ranges::count_if(length, [](int r) { return r > 100; }) / n;
    std::printf("%s,%d,%s,%s,%s,%d,%d,%d,%.5f,%.5f,%.5f,%.5f,%d,%d,%.4f,%.3f,%.5f\n", tag.c_str(), count, marketName.c_str(),
                baseName.c_str(), rivalName.c_str(), rivals, traders, games, draws, 1.96 * std::sqrt(draws * (1 - draws) / n),
                share, 1.96 * std::sqrt(std::max(0.0, squares - share * share) / n), length[games / 2],
                length[games * 9 / 10], after100, swaps, won);
}

constexpr const char* PlayHeader = "tag,players,market,base,rival,rival_seats,traders,games,draws,draws_ci,"
                                   "watched_share,watched_ci,median_rounds,p90_rounds,after_100,trades,watched_wins\n";

// ---- tuning ----

Policy Mutate(Policy p, Rng& rng) {
    auto scale = [&](double x, double most) { return std::clamp(x * std::exp(1.2 * (rng.unit() - 0.5)), 0.05, most); };
    for (int changes = 1 + rng.below(3); changes > 0; --changes)
        switch (rng.below(13)) {
        case 0: p.reserve = std::clamp(p.reserve + rng.below(241) - 120, 0, 1500); break;
        case 1: p.cushion = std::clamp(p.cushion + rng.below(241) - 120, 0, 1500); break;
        case 2: p.fear = std::clamp(p.fear + 0.5 * (rng.unit() - 0.5), 0.0, 2.0); break;
        case 3: p.bidPlain = scale(p.bidPlain, 10); break;
        case 4: p.bidComplete = scale(p.bidComplete, 20); break;
        case 5: p.bidDeny = scale(p.bidDeny, 20); break;
        case 6: p.buildCap = 3 + rng.below(3); break;
        case 7: p.leverage = !p.leverage; break;
        case 10: p.wary = !p.wary; break;
        case 8: p.pawnToBuy = !p.pawnToBuy; break;
        case 9: p.jailFear = rng.below(4) == 0 ? 1 << 20 : std::clamp(p.jailFear % (1 << 20) + rng.below(601) - 300, 0, 3000); break;
        default: {
            double& t = p.taste[rng.below(Groups)];
            t = rng.below(5) == 0 ? 0 : scale(std::max(t, 0.3), 5);
        }
        }
    return p;
}

// How many standard errors above the fair share the challengers finish with half the seats.
double Edge(const Policy& challenger, const Policy& incumbent, int count, int games, Market market, std::uint64_t run) {
    std::vector<double> share(games);
    ParallelFor(games, [&](int k) {
        const unsigned mask = SeatMask(count, count / 2, k);
        std::array<const Policy*, MaxPlayers> seats{};
        for (int i = 0; i < count; ++i)
            seats[i] = mask >> i & 1 ? &challenger : &incumbent;
        Game game(std::span(seats).first(count), {}, Seed(run, k));
        PlayWithTrades(game, {.market = market}, 500, Seed(run + 1, k));
        for (int i = 0; i < count; ++i)
            share[k] += mask >> i & 1 ? game.share(i) : 0.0;
        share[k] -= static_cast<double>(count / 2) / count;
    });
    double sum = 0, squares = 0;
    for (double s : share)
        sum += s, squares += s * s;
    const double mean = sum / games;
    return mean / std::sqrt((squares / games - mean * mean) / games + 1e-12);
}

// Hill climbing by self-play: a mutant that beats a table of incumbents three times over, on ever more
// games, takes their place.
void Tune(Options o) {
    const int count = o.whole("players", 4), steps = o.whole("steps", 300), games = o.whole("games", 3000);
    const std::string marketName = o.text("market", "none");
    const Market market = WantMarket(marketName);
    Policy best = WantPolicy(o.text("base", "buyall"));
    const int start = o.whole("seed", 1);
    if (!o.given.empty())
        Fail("unknown option " + o.given.begin()->first);
    Rng rng{static_cast<std::uint64_t>(count * 1000 + start)};
    int accepted = 0;
    for (int step = 0; step < steps; ++step) {
        const Policy next = Mutate(best, rng);
        const std::uint64_t run = 10000 + 10 * static_cast<std::uint64_t>(step);
        if (Edge(next, best, count, games, market, run) > 1.5 && Edge(next, best, count, 4 * games, market, run + 2) > 2
            && Edge(next, best, count, 12 * games, market, run + 4) > 3) {
            best = next;
            std::fprintf(stderr, "%s n=%d step %d: %s\n", marketName.c_str(), count, step, Describe(best).c_str());
            ++accepted;
        }
    }
    std::printf("%s,%d,%d,%d,%s\n", marketName.c_str(), count, steps, accepted, Describe(best).c_str());
}

// ---- forecast ----

// What the deeds alone say about the rest of the game, once every lot is sold. Build up every complete group and
// see what each player gains per turn on average. Whoever loses money goes broke, soonest first, and their lots go
// to the opponent who takes the most rent. If that stops with two or more players left, the game never ends.
struct Outlook {
    double worstDrift = 1e9; // the least any player gains per turn, before anyone goes broke
    bool draw = false;       // does the elimination stop short of a winner?
    double chance = 0;       // if so, the chance that none of those left goes broke by bad luck
};

Outlook Forecast(const Game& now, int salary) {
    Game game = now;
    Outlook outlook;
    std::array<double, MaxPlayers> wealth{};
    for (int i = 0; i < game.count; ++i)
        wealth[i] = now.worth(i);
    game.mortgaged.fill(false);
    for (bool first = true; game.alive > 1; first = false) {
        std::array<double, MaxPlayers> owed{}, square{}, repairs{};
        double allOwed = 0, allSquare = 0;
        for (int g = 0; g < Groups; ++g)
            for (int k = 0; k < GroupTable[g].size; ++k) {
                const int sq = GroupTable[g].lots[k], i = game.owner[sq];
                if (GroupTable[g].house > 0 && game.completes(i, g))
                    game.houses[sq] = 5, repairs[i] += 1.1;
            }
        for (const Group& g : GroupTable)
            for (int k = 0; k < g.size; ++k) {
                const int sq = g.lots[k], i = game.owner[sq];
                const double chance = Landing[sq] * RollsPerTurn, due = game.rent(sq, 7);
                owed[i] += chance * due, allOwed += chance * due;
                square[i] += chance * due * due, allSquare += chance * due * due;
            }
        int broke = -1, heir = -1;
        double soonest = 0, chance = 1;
        for (int i = 0; i < game.count; ++i) {
            if (game.players[i].out)
                continue;
            const double drift = 0.185 * salary - 6.6 - repairs[i] + owed[i] * (game.alive - 1) - (allOwed - owed[i]);
            const double variance = 2100 + 0.15 * salary * salary + square[i] * (game.alive - 1) + allSquare - square[i];
            if (first)
                outlook.worstDrift = std::min(outlook.worstDrift, drift);
            if (drift > 0)
                chance *= 1 - std::exp(-2 * drift * wealth[i] / variance);
            else if (broke < 0 || wealth[i] / -drift < soonest)
                broke = i, soonest = wealth[i] / -drift;
        }
        if (broke < 0) {
            outlook.draw = true, outlook.chance = chance;
            break;
        }
        for (int i = 0; i < game.count; ++i)
            if (i != broke && !game.players[i].out && (heir < 0 || owed[i] > owed[heir]))
                heir = i;
        game.houses.fill(0);
        for (int sq = 0; sq < Squares; ++sq)
            if (game.owner[sq] == broke)
                game.transfer(sq, heir);
        wealth[heir] += wealth[broke];
        game.players[broke].out = true, --game.alive;
    }
    return outlook;
}

void ForecastAll(Options o) {
    const int count = o.whole("players", 4), games = o.whole("games", 1000), limit = o.whole("limit", 10000);
    const std::string marketName = o.text("market", "none");
    const Policy policy = WantPolicy(o.text("base", "buyall"));
    TradeRules trade;
    trade.market = WantMarket(marketName);
    // When to look: once the last lot is sold, or at a given round, as reopening the market each round is slow.
    const int at = o.whole("at", 0);
    if (at == 0 && trade.market > Market::Thumb)
        Fail("with real trading, say at which round to forecast: at=30");
    Rules rules;
    rules.salary = o.whole("salary", rules.salary);
    const std::uint64_t seed = static_cast<std::uint64_t>(o.number("seed", 1));

    struct Line {
        bool sold = false, group = false, draw = false;
        Outlook outlook;
    };
    std::vector<Line> lines(games);
    ParallelFor(games, [&](int k) {
        const std::vector<const Policy*> seats(count, &policy);
        Game game(seats, rules, Seed(seed, k));
        if (at > 0)
            PlayWithTrades(game, trade, at, Seed(seed, k));
        while (at == 0 && !game.over() && game.unsold > 0 && game.rounds < limit)
            PlayWithTrades(game, trade, game.rounds + 1, 0);
        Line& line = lines[k];
        if (!game.over() && game.unsold == 0) {
            line.sold = true, line.outlook = Forecast(game, rules.salary);
            for (int i = 0; i < count; ++i)
                line.group |= game.sets[i] != 0;
        }
        PlayWithTrades(game, trade, limit, ~Seed(seed, k));
        line.draw = !game.over();
    });

    int sold = 0, draws = 0, soldDraws = 0, byGroup = 0, byDrift = 0, byCascade = 0, saidDraw = 0;
    double soft = 0;
    std::map<int, std::pair<int, int>> bins; // worst drift in steps of $5 -> games, draws
    for (const Line& l : lines) {
        draws += l.draw;
        if (!l.sold)
            continue;
        ++sold, soldDraws += l.draw, soft += l.outlook.chance;
        byGroup += l.draw == !l.group, byDrift += l.draw == (l.outlook.worstDrift > 0);
        byCascade += l.draw == l.outlook.draw, saidDraw += l.outlook.draw;
        auto& [n, d] = bins[static_cast<int>(std::floor(std::max(l.outlook.worstDrift, -200.0) / 5))];
        ++n, d += l.draw;
    }
    std::printf("%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.1f,", count, marketName.c_str(), rules.salary, games, sold, draws, soldDraws,
                byGroup, byDrift, byCascade, saidDraw, soft);
    for (bool first = true; const auto& [bin, tally] : bins)
        std::printf("%s%d:%d:%d", std::exchange(first, false) ? "" : "|", bin * 5, tally.first, tally.second);
    std::printf("\n");
}

// ---- for the theory: the board, positions to forecast from, and what players gain per turn in frozen ones ----

void PrintBoard() {
    for (int sq = 0; sq < Squares; ++sq)
        if (const Square& s = Board[sq]; s.group >= 0) {
            std::printf("%d,%d,%s,%d", sq, s.group, GroupNames[s.group].data(), s.price);
            for (int r : s.rent)
                std::printf(",%d", r);
            std::printf("\n");
        }
}

std::string OwnersOf(const Game& game) {
    std::string text;
    for (const Group& g : GroupTable)
        for (int k = 0; k < g.size; ++k)
            text += static_cast<char>('0' + game.owner[g.lots[k]]);
    return text;
}

// One line per game still going once the last lot is sold (or at round `at`): the owners of the lots, group by
// group, each player's cash and worth, and then, with everybody's worth multiplied by `scale` and trading by the
// rules of the market `then`, how it went on.
void Positions(Options o) {
    const int count = o.whole("players", 4), games = o.whole("games", 1000), limit = o.whole("limit", 5000);
    const int at = o.whole("at", 0);
    const double scale = o.number("scale", 1);
    const Policy policy = WantPolicy(o.text("base", "buyall"));
    TradeRules trade;
    const std::string marketName = o.text("market", "none");
    trade.market = WantMarket(marketName);
    TradeRules then = trade;
    then.market = WantMarket(o.text("then", marketName));
    Rules rules;
    rules.salary = o.whole("salary", rules.salary);
    const std::uint64_t seed = static_cast<std::uint64_t>(o.number("seed", 1));
    std::vector<std::string> lines(games);
    ParallelFor(games, [&](int k) {
        const std::vector<const Policy*> seats(count, &policy);
        Game game(seats, rules, Seed(seed, k));
        if (at > 0)
            PlayWithTrades(game, trade, at, Seed(seed, k));
        while (at == 0 && !game.over() && game.unsold > 0 && game.rounds < limit)
            PlayWithTrades(game, trade, game.rounds + 1, 0);
        if (game.over() || game.unsold > 0)
            return;
        std::string line = std::to_string(count) + ';' + std::to_string(rules.salary) + ';' + OwnersOf(game);
        auto column = [&](auto field) {
            line += ';';
            for (int i = 0; i < count; ++i)
                line += (i ? "," : "") + std::to_string(field(i));
        };
        column([&](int i) { return game.players[i].out ? -1 : game.players[i].cash; });
        column([&](int i) { return static_cast<int>(scale * game.worth(i)); });
        for (int i = 0; i < count; ++i)
            if (!game.players[i].out)
                game.players[i].cash += static_cast<int>((scale - 1) * game.worth(i));
        PlayWithTrades(game, then, limit, ~Seed(seed, k));
        column([&](int i) { return game.players[i].outRound; });
        column([&](int i) { return game.players[i].outTo; });
        lines[k] = line + '\n';
    });
    for (const std::string& line : lines)
        std::printf("%s", line.c_str());
}

// What players gain per turn with the lots dealt out at random, a third of the groups whole, and cash no object:
// the owners, the buildings on each lot, and each player's gain.
void Gains(Options o) {
    const int games = o.whole("games", 400), rounds = o.whole("rounds", 60000);
    const Policy policy = WantPolicy("buyall");
    std::vector<std::string> lines(games);
    ParallelFor(games, [&](int k) {
        const int count = 2 + k % (MaxPlayers - 1);
        Rng rng{Seed(77, k)};
        Rules rules;
        rules.salary = k % 2 ? 200 : 100;
        const std::vector<const Policy*> seats(count, &policy);
        Game game(seats, rules, rng.next());
        for (const Group& g : GroupTable) {
            const int one = rng.below(count);
            const bool whole = rng.below(3) == 0;
            for (int j = 0; j < g.size; ++j)
                game.transfer(g.lots[j], whole ? one : rng.below(count));
        }
        for (int i = 0; i < count; ++i)
            game.players[i].cash = 400'000'000;
        game.playUntil(60); // build, and settle in
        std::array<int, MaxPlayers> before{};
        for (int i = 0; i < count; ++i)
            before[i] = game.players[i].cash;
        const int from = game.rounds;
        game.playUntil(from + rounds);
        std::string line = std::to_string(count) + ';' + std::to_string(rules.salary) + ';' + OwnersOf(game) + ';';
        for (const Group& g : GroupTable)
            for (int j = 0; j < g.size; ++j)
                line += static_cast<char>('0' + game.houses[g.lots[j]]);
        for (int i = 0; i < count; ++i)
            line += (i ? ',' : ';') + std::to_string((game.players[i].cash - before[i]) / static_cast<double>(game.rounds - from));
        lines[k] = line + '\n';
    });
    for (const std::string& line : lines)
        std::printf("%s", line.c_str());
}

} // namespace

int main(int argc, char** argv) {
    const std::string what = argc > 1 ? argv[1] : "";
    Options options;
    for (int k = 2; k < argc; ++k) {
        const std::string arg = argv[k];
        const std::size_t eq = arg.find('=');
        if (eq == std::string::npos)
            Fail("options look like name=value, not " + arg);
        options.given[arg.substr(0, eq)] = arg.substr(eq + 1);
    }
    if (what == "play")
        Play(options);
    else if (what == "tune")
        Tune(options);
    else if (what == "forecast")
        ForecastAll(options);
    else if (what == "positions")
        Positions(options);
    else if (what == "gains")
        Gains(options);
    else if (what == "board")
        PrintBoard();
    else if (what == "header")
        std::printf("%s", PlayHeader);
    else if (what == "strategies")
        for (const Strategy& s : Strategies)
            std::printf("%s,%s\n", s.name.data(), s.about.data());
    else
        Fail("play, tune, forecast, positions, gains, board, header or strategies");
}
