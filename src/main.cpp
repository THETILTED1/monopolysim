// The experiments. Each prints CSV on stdout and its progress on stderr.
#include "trade.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <thread>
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

// Cornell's players (Friedman et al. 2009): buy what they land on above a $200 reserve or the worst
// rent, never bid, never trade, one roll a turn.
constexpr Policy Cornell{.reserve = 200, .fear = 1.0, .bidPlain = 1.0, .bidComplete = 1.0, .bidDeny = 1.0,
                         .buildCap = 5, .leverage = false, .jailFear = 0};
constexpr Rules CornellRules{.extraRolls = false, .auctions = false};

// What `tune` settled on. With seven or more it found nothing better than the starting guess.
constexpr std::array<Policy, MaxPlayers + 1> Tuned{{
    {}, {}, // nobody plays alone
    {27, 0.00, 0.86, 4.53, 2.00, 5, true, 300}, // 2 players, 2 improvements
    {22, 0.25, 1.30, 4.67, 2.00, 5, true, 300}, // 3 players, 2 improvements
    {31, 0.25, 2.26, 5.00, 2.00, 5, true, 130}, // 4 players, 3 improvements
    {26, 0.25, 2.22, 2.04, 2.00, 5, true, 466}, // 5 players, 4 improvements
    {78, 0.25, 1.41, 3.00, 2.00, 5, true, 66}, // 6 players, 2 improvements
    {100, 0.25, 1.00, 3.00, 2.00, 5, true, 300}, // 7 players, 0 improvements
    {100, 0.25, 1.00, 3.00, 2.00, 5, true, 300}, // 8 players, 0 improvements
}};

struct Outcome {
    int rounds = 0; // when it ended, or the limit
    int alive = 0;
    int trades = 0;
    bool monopoly = false;
};

constexpr const char* ReportHeader =
    "play,players,games,draws,ci95,going_at_100,going_at_500,going_at_1000,nobody_out,monopoly,draws_with_monopoly,trades\n";

void Report(const char* name, int count, const std::vector<Outcome>& games) {
    const double n = static_cast<double>(games.size());
    auto part = [&](auto test) { return std::ranges::count_if(games, test) / n; };
    auto going = [&](int round) { return part([&](const Outcome& g) { return g.alive > 1 || g.rounds > round; }); };
    const double draws = part([](const Outcome& g) { return g.alive > 1; });
    const double intact = part([&](const Outcome& g) { return g.alive == count; });
    const double monopoly = part([](const Outcome& g) { return g.monopoly; });
    const double both = part([](const Outcome& g) { return g.monopoly && g.alive > 1; });
    double trades = 0;
    for (const Outcome& g : games)
        trades += g.trades / n;
    std::printf("%s,%d,%.0f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.2f\n", name, count, n, draws,
                1.96 * std::sqrt(draws * (1 - draws) / n), going(100), going(500), going(1000), intact, monopoly,
                monopoly > 0 ? both / monopoly : 0.0, trades);
    std::fflush(stdout);
}

std::vector<Outcome> Play(const Policy& policy, Rules rules, int count, int games, int limit,
                          const TradeRules* trade = nullptr) {
    std::vector<Outcome> results(games);
    const std::vector<const Policy*> seats(count, &policy);
    ParallelFor(games, [&](int k) {
        Game game(seats, rules, Seed(1, k));
        int trades = 0;
        if (trade)
            trades = PlayWithTrades(game, *trade, limit, Seed(2, k));
        else
            game.playUntil(limit);
        results[k] = {game.rounds, game.alive, trades, game.monopoly};
    });
    return results;
}

// ---- tuning ----

Policy Mutate(Policy p, Rng& rng) {
    auto scale = [&](double x) { return x * std::exp(0.6 * (rng.unit() - 0.5) * 2); };
    for (int changes = 1 + rng.below(3); changes > 0; --changes)
        switch (rng.below(8)) {
        case 0: p.reserve = std::clamp(p.reserve + rng.below(161) - 80, 0, 1000); break;
        case 1: p.fear = std::clamp(p.fear + 0.5 * (rng.unit() - 0.5), 0.0, 2.0); break;
        case 2: p.bidPlain = std::clamp(scale(p.bidPlain), 0.3, 5.0); break;
        case 3: p.bidComplete = std::clamp(scale(p.bidComplete), 0.3, 20.0); break;
        case 4: p.bidDeny = std::clamp(scale(p.bidDeny), 0.3, 20.0); break;
        case 5: p.buildCap = 3 + rng.below(3); break;
        case 6: p.leverage = !p.leverage; break;
        case 7: p.jailFear = std::clamp(p.jailFear + rng.below(601) - 300, 0, 3000); break;
        }
    return p;
}

// How much more than its fair share a challenger wins against a table of incumbents, in standard errors.
double Edge(const Policy& challenger, const Policy& incumbent, int count, int games, std::uint64_t run, double* mean = nullptr) {
    std::vector<double> share(games);
    ParallelFor(games, [&](int k) {
        std::vector<const Policy*> seats(count, &incumbent);
        seats[k % count] = &challenger;
        Game game(seats, {}, Seed(run, k));
        game.playUntil(500);
        share[k] = game.share(k % count) - 1.0 / count;
    });
    double sum = 0, squares = 0;
    for (double s : share)
        sum += s, squares += s * s;
    const double m = sum / games;
    if (mean)
        *mean = m;
    return m / std::sqrt((squares / games - m * m) / games);
}

void Print(const Policy& p) {
    std::printf("{%d, %.2f, %.2f, %.2f, %.2f, %d, %s, %d}", p.reserve, p.fear, p.bidPlain, p.bidComplete, p.bidDeny,
                p.buildCap, p.leverage ? "true" : "false", p.jailFear);
}

// Hill climbing by self-play: a mutant that beats a table of incumbents twice takes their place.
void Tune(int count, int steps, int games) {
    Policy best{};
    Rng rng{static_cast<std::uint64_t>(count)};
    int accepted = 0;
    for (int step = 0; step < steps; ++step) {
        const Policy next = Mutate(best, rng);
        double mean = 0;
        if (Edge(next, best, count, games, 100 + 2 * step) > 2 && Edge(next, best, count, 4 * games, 101 + 2 * step, &mean) > 3) {
            best = next;
            ++accepted;
            std::fprintf(stderr, "n=%d step %d: +%.2f%%\n", count, step, 100 * mean);
        }
    }
    std::printf("    ");
    Print(best);
    std::printf(", // %d players, %d improvements\n", count, accepted);
    std::fflush(stdout);
}

// `traders` seats trade among themselves and the rest refuse every deal. If refusing were best, the
// traders would do no better than the fair share.
void Holdouts(int count, int traders, int games, TradeRules rules) {
    std::vector<double> share(games);
    std::vector<char> drawn(games);
    const std::vector<const Policy*> seats(count, &Tuned[count]);
    ParallelFor(games, [&](int k) {
        Game game(seats, {}, Seed(1, k));
        TradeRules mine = rules;
        mine.traders = 0;
        for (int t = 0; t < traders; ++t)
            mine.traders |= 1u << (k + t * (count / traders)) % count;
        PlayWithTrades(game, mine, 2000, Seed(2, k));
        for (int i = 0; i < count; ++i)
            if (mine.traders >> i & 1)
                share[k] += game.share(i) / traders;
        drawn[k] = !game.over();
    });
    double sum = 0, squares = 0;
    for (double s : share)
        sum += s, squares += s * s;
    const double mean = sum / games, ci = 1.96 * std::sqrt((squares / games - mean * mean) / games);
    std::printf("%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.4f\n", count, traders, games, 1.0 / count, mean, ci,
                traders < count ? (1 - traders * mean) / (count - traders) : NAN,
                std::ranges::count(drawn, 1) / static_cast<double>(games));
    std::fflush(stdout);
}

int Usage() {
    std::fprintf(stderr, "usage: monopolysim cornell [games]\n"
                         "       monopolysim tune    [steps] [games] [players]\n"
                         "       monopolysim hold    [games]          no trades, two to eight players\n"
                         "       monopolysim trade   [games] [draw value] [players]\n"
                         "       monopolysim holdout [games] [players]  only some seats will trade\n");
    return 2;
}

} // namespace

int main(int argc, char** argv) {
    const std::string_view what = argc > 1 ? argv[1] : "";
    auto arg = [&](int k, double fallback) { return argc > k ? std::atof(argv[k]) : fallback; };
    if (what == "cornell") {
        std::printf(ReportHeader);
        for (int n = 2; n <= MaxPlayers; ++n)
            Report("cornell", n, Play(Cornell, CornellRules, n, static_cast<int>(arg(2, 20000)), 10000));
    } else if (what == "tune") {
        for (int n = 2; n <= MaxPlayers; ++n)
            if (arg(4, n) == n)
                Tune(n, static_cast<int>(arg(2, 300)), static_cast<int>(arg(3, 4000)));
    } else if (what == "hold") {
        std::printf(ReportHeader);
        for (int n = 2; n <= MaxPlayers; ++n)
            Report("hold", n, Play(Tuned[n], {}, n, static_cast<int>(arg(2, 20000)), 10000));
    } else if (what == "trade") {
        std::printf(ReportHeader);
        TradeRules trade;
        trade.drawValue = arg(3, 1);
        for (int n = 2; n <= MaxPlayers; ++n)
            if (arg(4, n) == n)
                Report(trade.drawValue == 1 ? "trade" : "trade-win-only", n,
                       Play(Tuned[n], {}, n, static_cast<int>(arg(2, 200)), 2000, &trade));
    } else if (what == "holdout") {
        std::printf("players,traders,games,fair,trader_share,ci95,holdout_share,draws\n");
        for (int n = 3; n <= MaxPlayers; ++n)
            if (arg(3, n) == n) {
                Holdouts(n, 2, static_cast<int>(arg(2, 200)), {});
                if (n > 3)
                    Holdouts(n, n - 1, static_cast<int>(arg(2, 200)), {});
            }
    } else {
        return Usage();
    }
}
