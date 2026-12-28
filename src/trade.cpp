#include "trade.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

using Chances = std::array<double, MaxPlayers>;

Chances PlayOut(const Game& from, int playouts, const TradeRules& rules, Rng& rng) {
    Chances total{};
    for (int k = 0; k < playouts; ++k) {
        Game game = from;
        game.reseed(rng.next());
        const int end = from.rounds + rules.horizon;
        while (!game.over() && !game.settled() && game.rounds < end)
            game.playUntil(game.rounds + 1);
        const double worth = game.over() ? 1.0 : rules.drawValue;
        for (int i = 0; i < game.count; ++i)
            total[i] += worth * game.share(i);
    }
    for (double& t : total)
        t /= playouts;
    return total;
}

Chances After(const Game& from, const Deal& deal, int playouts, const TradeRules& rules, Rng& rng) {
    Game game = from;
    Apply(game, deal);
    return PlayOut(game, playouts, rules, rng);
}

// Every deal between two players that completes a group for at least one of them.
std::vector<Deal> Candidates(const Game& game, unsigned traders) {
    std::vector<Deal> deals;
    for (int a = 0; a < game.count; ++a)
        for (int b = a + 1; b < game.count; ++b) {
            if (game.players[a].out || game.players[b].out || !(traders >> a & traders >> b & 1))
                continue;
            std::array<int, Groups> shared{};
            int n = 0;
            for (int g = 0; g < Utilities; ++g) // both utilities together never decide a game
                if (game.held[a][g] && game.held[b][g] && game.held[a][g] + game.held[b][g] == GroupTable[g].size)
                    shared[n++] = g;
            const int cashA = game.players[a].cash, cashB = game.players[b].cash;
            for (int x = 0; x < n; ++x) {
                for (int y = 0; y < n; ++y)
                    if (x != y)
                        for (int cash : {0, cashA / 4, cashA / 2, -cashB / 4, -cashB / 2})
                            deals.push_back({a, b, shared[x], shared[y], cash});
                for (int eighths : {2, 4, 6}) {
                    deals.push_back({a, b, shared[x], -1, cashA * eighths / 8});
                    deals.push_back({a, b, -1, shared[x], -cashB * eighths / 8});
                }
            }
        }
    return deals;
}

} // namespace

void Apply(Game& game, const Deal& deal) {
    game.pay(deal.cash >= 0 ? deal.a : deal.b, std::abs(deal.cash), deal.cash >= 0 ? deal.b : deal.a);
    auto hand = [&](int g, int from, int to) {
        if (g < 0)
            return;
        for (int k = 0; k < GroupTable[g].size; ++k)
            if (int sq = GroupTable[g].lots[k]; game.owner[sq] == from) {
                game.transfer(sq, to);
                if (game.mortgaged[sq]) // the new owner owes the bank its interest at once
                    game.pay(to, Interest(sq), Bank);
            }
    };
    hand(deal.toA, deal.b, deal.a);
    hand(deal.toB, deal.a, deal.b);
    for (int i : {deal.a, deal.b})
        if (!game.players[i].out)
            game.manage(i);
}

int Trade(Game& game, const TradeRules& rules, Rng& rng) {
    int struck = 0;
    while (!game.over()) {
        if (game.alive == 2 && rules.drawValue == 1)
            break; // zero-sum: whatever helps one side hurts the other as much
        const std::vector<Deal> deals = Candidates(game, rules.traders);
        if (deals.empty())
            break;
        const Chances now = PlayOut(game, 2 * rules.confirm, rules, rng);

        struct Scored { double gain; Deal deal; };
        std::vector<Scored> scored;
        for (const Deal& deal : deals) {
            const Chances then = After(game, deal, rules.screen, rules, rng);
            const double gain = std::min(then[deal.a] - now[deal.a], then[deal.b] - now[deal.b]);
            if (gain > 0)
                scored.push_back({gain, deal});
        }
        std::ranges::sort(scored, std::greater{}, &Scored::gain);
        if (static_cast<int>(scored.size()) > rules.finalists)
            scored.resize(rules.finalists);

        // Fresh playouts, and both sides must gain by more than two standard errors, so that the
        // luckiest of many noisy candidates does not pass for a good one.
        double best = 0;
        Deal chosen;
        for (const Scored& s : scored) {
            const Chances then = After(game, s.deal, rules.confirm, rules, rng);
            auto gain = [&](int i) {
                const double var = now[i] * (1 - now[i]) / (2 * rules.confirm) + then[i] * (1 - then[i]) / rules.confirm;
                const double g = then[i] - now[i];
                return g > 2 * std::sqrt(var) ? g : 0.0;
            };
            if (const double product = gain(s.deal.a) * gain(s.deal.b); product > best)
                best = product, chosen = s.deal;
        }
        if (best == 0)
            break;
        Apply(game, chosen);
        ++struck;
    }
    return struck;
}

int PlayWithTrades(Game& game, const TradeRules& rules, int limit, std::uint64_t seed) {
    Rng rng{seed};
    int struck = 0, seen = 0, checked = 0;
    while (!game.over() && game.rounds < limit) {
        game.playTurn();
        if (game.over())
            break;
        if (game.deals != seen || game.rounds >= checked + std::max(25, checked / 2)) {
            struck += Trade(game, rules, rng);
            seen = game.deals, checked = game.rounds;
        }
    }
    return struck;
}
