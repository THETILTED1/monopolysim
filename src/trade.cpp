#include "trade.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr std::size_t MaxBundles = 400, MaxCandidates = 600;

int PriceOf(const Game& game, int g, int holder) { // printed price of what `holder` has of a group
    int price = 0;
    for (int k = 0; k < GroupTable[g].size; ++k)
        if (int sq = GroupTable[g].lots[k]; game.owner[sq] == holder)
            price += Board[sq].price;
    return price;
}

// The rule of thumb: whenever a swap completes a street group for both sides, make it, taking the pair
// closest in price and evening out the rest in cash. Deals inside `except` are left alone.
bool SwapByThumb(Game& game, unsigned traders, const Deal* except) {
    for (int turn = 0; turn < game.count; ++turn) {
        const int a = (game.current + turn) % game.count;
        for (int b = 0; b < game.count; ++b) {
            if (a == b || game.players[a].out || game.players[b].out || !(traders >> a & traders >> b & 1)
                || (except && except->includes(a) && except->includes(b)))
                continue;
            int best = 1 << 30, toA = -1, toB = -1, due = 0;
            auto shared = [&](int g) {
                return game.held[a][g] && game.held[b][g] && game.held[a][g] + game.held[b][g] == GroupTable[g].size;
            };
            for (int x = 0; x < StreetGroups; ++x)
                for (int y = 0; y < StreetGroups; ++y)
                    if (x != y && shared(x) && shared(y)) {
                        const int gap = PriceOf(game, x, b) - PriceOf(game, y, a);
                        if (std::abs(gap) < best)
                            best = std::abs(gap), toA = x, toB = y, due = gap;
                    }
            if (toA < 0)
                continue;
            Deal deal;
            deal.party = {a, b, -1};
            due = std::clamp(due, -game.players[b].cash, game.players[a].cash);
            deal.pays = {due, -due, 0};
            deal.to[toA] = static_cast<std::int8_t>(a);
            deal.to[toB] = static_cast<std::int8_t>(b);
            Apply(game, deal);
            return true;
        }
    }
    return false;
}

using Sample = std::vector<Chances>;

// The same seed deals the same dice before and after a trade, so the two can be compared pair by pair.
Sample PlayOut(const Game& from, int playouts, const TradeRules& rules, std::uint64_t seed, const Deal* except) {
    Sample sample(playouts);
    for (int k = 0; k < playouts; ++k) {
        Game game = from;
        game.reseed(Rng{seed + k}.next());
        const int end = from.rounds + rules.horizon + rules.horizon / 300 * from.rounds;
        int seen = -1, looked = from.rounds;
        while (!game.over() && game.rounds < end) {
            if (game.rounds >= looked + 8) {
                if (game.settled())
                    break;
                looked = game.rounds;
            }
            if (except && game.deals != seen) {
                while (!game.over() && SwapByThumb(game, rules.traders, except))
                    ;
                seen = game.deals;
                if (game.over())
                    break;
            }
            game.playTurn();
        }
        const double worth = game.over() ? 1.0 : rules.drawValue;
        for (int i = 0; i < game.count; ++i)
            sample[k][i] = static_cast<float>(worth * game.share(i));
    }
    return sample;
}

Sample After(const Game& from, const Deal& deal, int playouts, const TradeRules& rules, std::uint64_t seed, const Deal* except) {
    Game game = from;
    Apply(game, deal);
    return PlayOut(game, playouts, rules, seed, except);
}

struct Gain {
    double mean, error;
};

Gain Compare(const Sample& now, const Sample& then, int i) {
    double sum = 0, squares = 0;
    for (std::size_t k = 0; k < then.size(); ++k) {
        const double d = then[k][i] - now[k][i];
        sum += d, squares += d * d;
    }
    const double n = static_cast<double>(then.size()), mean = sum / n;
    return {mean, std::sqrt(std::max(0.0, squares / n - mean * mean) / n)};
}

double WorstGain(const Sample& now, const Sample& then, const Deal& deal) {
    double worst = 1;
    for (int i : deal.party)
        if (i >= 0)
            worst = std::min(worst, Compare(now, then, i).mean);
    return worst;
}

Chances Mean(const Sample& sample) {
    Chances mean{};
    for (const Chances& c : sample)
        for (int i = 0; i < MaxPlayers; ++i)
            mean[i] += c[i] / static_cast<float>(sample.size());
    return mean;
}

// ---- candidate deals ----

// Every way to hand the groups the parties hold to one party or another, where someone ends up with a
// complete group and every party either gives or gets.
void Assign(const Game& game, Market market, int steps, Deal deal, int g, int assigned, std::vector<Deal>& out) {
    const int parties = deal.party[2] < 0 ? 2 : 3;
    if (g == Groups || assigned == 3) {
        std::array<bool, 3> completes{}, moves{};
        bool any = false;
        int streets = 0, sideways = 0;
        for (int h = 0; h < Groups; ++h) {
            if (deal.to[h] < 0)
                continue;
            int total = 0;
            for (int p = 0; p < parties; ++p) {
                total += game.held[deal.party[p]][h];
                moves[p] |= game.held[deal.party[p]][h] || deal.to[h] == deal.party[p];
            }
            const bool complete = total == GroupTable[h].size && h != Utilities;
            any |= complete;
            (complete ? streets : sideways) += 1;
            for (int p = 0; p < parties; ++p)
                completes[p] |= complete && deal.to[h] == deal.party[p];
        }
        if (!any || !moves[0] || !moves[1] || (parties == 3 && !moves[2]))
            return;
        if (market < Market::Bundles && (sideways || streets > 2 || (streets == 2 && !(completes[0] && completes[1]))))
            return;
        if (market == Market::Sales && streets != 1)
            return;

        // Whoever completes a group pays whoever does not, or throws in something else; when everyone does,
        // either way or not at all.
        auto offer = [&](std::array<int, 3> pays) {
            Deal d = deal;
            d.pays = pays;
            out.push_back(d);
        };
        const auto cash = [&](int p) { return game.players[deal.party[p]].cash; };
        if (parties == 2) {
            const bool both = completes[0] == completes[1];
            if (both || sideways)
                offer({0, 0, 0});
            for (int payer = 0; payer < 2; ++payer)
                if (both || completes[payer])
                    for (int step = 1; step < steps; ++step) {
                        const int sum = static_cast<int>(static_cast<long>(cash(payer)) * step / steps);
                        if (sum > 0 && !(both && 2 * step > steps))
                            offer({payer ? -sum : sum, payer ? sum : -sum, 0});
                    }
        } else {
            const int buyers = completes[0] + completes[1] + completes[2];
            if (buyers == 3 || sideways)
                offer({0, 0, 0});
            if (buyers < 3)
                for (int step = 1; step < steps; ++step) {
                    std::array<int, 3> pays{};
                    int due = 0;
                    for (int p = 0; p < 3; ++p)
                        if (completes[p])
                            due += pays[p] = static_cast<int>(static_cast<long>(cash(p)) * step / steps) / (3 - buyers) * (3 - buyers);
                    for (int p = 0; p < 3; ++p)
                        if (!completes[p])
                            pays[p] = -due / (3 - buyers);
                    offer(pays);
                }
        }
        return;
    }

    Assign(game, market, steps, deal, g + 1, assigned, out);
    int holders = 0;
    for (int p = 0; p < parties; ++p)
        holders += game.held[deal.party[p]][g] > 0;
    if (holders == 0)
        return;
    int total = 0;
    for (int p = 0; p < parties; ++p)
        total += game.held[deal.party[p]][g];
    // Part of a street group is worth nothing to a playout; part of the railroads or utilities is.
    if (total < GroupTable[g].size && g < StreetGroups)
        return;
    for (int k = 0; k < GroupTable[g].size; ++k)
        if (game.houses[GroupTable[g].lots[k]])
            return;
    if (g < StreetGroups && holders == 1)
        return; // a group already complete stays where it is
    for (int p = 0; p < parties; ++p)
        if (game.held[deal.party[p]][g] < total) {
            Deal next = deal;
            next.to[g] = static_cast<std::int8_t>(deal.party[p]);
            Assign(game, market, steps, next, g + 1, assigned + 1, out);
        }
}

// Every sale and swap the market allows, and of the looser deals, which can run to thousands, a random few
// hundred.
std::vector<Deal> Candidates(const Game& game, const TradeRules& rules, Rng& rng) {
    std::vector<int> open;
    for (int i = 0; i < game.count; ++i)
        if (!game.players[i].out && rules.traders >> i & 1)
            open.push_back(i);
    const int n = static_cast<int>(open.size());
    auto between = [&](Market market, int parties) {
        std::vector<Deal> found;
        for (int a = 0; a < n; ++a)
            for (int b = a + 1; b < n; ++b)
                for (int c = parties == 3 ? b + 1 : n - 1; c < n; ++c) {
                    Deal deal;
                    deal.party = {open[a], open[b], parties == 3 ? open[c] : -1};
                    Assign(game, market, rules.cashSteps, deal, 0, 0, found);
                }
        return found;
    };
    std::vector<Deal> deals = between(std::min(rules.market, Market::Swaps), 2);
    auto addSome = [&](std::vector<Deal> more, std::size_t upTo) {
        for (std::size_t k = 0; k < more.size() && deals.size() < upTo; ++k) {
            std::swap(more[k], more[k + rng.below(static_cast<int>(more.size() - k))]);
            deals.push_back(more[k]);
        }
    };
    if (rules.market >= Market::Bundles)
        addSome(between(Market::Bundles, 2), MaxBundles);
    if (rules.market == Market::Threeway)
        addSome(between(Market::Threeway, 3), MaxCandidates);
    return deals;
}

} // namespace

void Apply(Game& game, const Deal& deal) {
    std::array<int, 3> owed = deal.pays;
    for (int from = 0; from < 3; ++from)
        for (int to = 0; to < 3; ++to)
            if (owed[from] > 0 && owed[to] < 0) {
                const int sum = std::min(owed[from], -owed[to]);
                game.pay(deal.party[from], sum, deal.party[to]);
                owed[from] -= sum, owed[to] += sum;
            }
    std::array<int, 3> interest{};
    for (int g = 0; g < Groups; ++g)
        for (int k = 0; deal.to[g] >= 0 && k < GroupTable[g].size; ++k) {
            const int sq = GroupTable[g].lots[k];
            if (game.owner[sq] == Bank || game.owner[sq] == deal.to[g] || !deal.includes(game.owner[sq]))
                continue;
            game.transfer(sq, deal.to[g]);
            for (int p = 0; p < 3; ++p)
                if (game.mortgaged[sq] && deal.party[p] == deal.to[g])
                    interest[p] += Interest(sq);
        }
    for (int p = 0; p < 3; ++p)
        if (deal.party[p] >= 0 && interest[p] && !game.over())
            game.pay(deal.party[p], interest[p], Bank);
    for (int i : deal.party)
        if (i >= 0 && !game.players[i].out && !game.over())
            game.manage(i);
}

void Trade(Game& game, const TradeRules& rules, Rng& rng, std::vector<Struck>& struck) {
    for (int deals = 0; deals < 12 && !game.over(); ++deals) {
        if (game.alive == 2 && rules.drawValue == 1)
            return; // zero-sum: whatever helps one side hurts the other as much
        struct Scored { double gain; Deal deal; };
        std::vector<Scored> field;
        for (const Deal& deal : Candidates(game, rules, rng))
            field.push_back({0, deal});
        if (field.empty())
            return;

        // Thin the field in two rounds, a rough one only if it is large.
        auto thin = [&](int playouts, std::size_t keep) {
            const std::uint64_t seed = rng.next();
            const Sample now = PlayOut(game, playouts, rules, seed, nullptr);
            for (Scored& s : field)
                s.gain = WorstGain(now, After(game, s.deal, playouts, rules, seed, nullptr), s.deal);
            std::ranges::sort(field, std::greater{}, &Scored::gain);
            field.resize(std::min(field.size(), keep));
        };
        if (field.size() > 64)
            thin(rules.screen / 4, std::max<std::size_t>(48, field.size() / 4));
        thin(rules.screen, rules.finalists);
        std::erase_if(field, [](const Scored& s) { return s.gain <= 0; });
        if (field.empty())
            return;

        // Fresh playouts for the finalists, and every party must gain by a clear margin, so that the
        // luckiest of many noisy candidates does not pass for a good one.
        const std::uint64_t seed = rng.next();
        Sample now;
        if (!rules.anticipate)
            now = PlayOut(game, rules.confirm, rules, seed, nullptr);
        double best = 0;
        Struck chosen;
        for (const Scored& s : field) {
            const Deal* except = rules.anticipate ? &s.deal : nullptr;
            if (rules.anticipate)
                now = PlayOut(game, rules.confirm, rules, seed, except);
            const Sample then = After(game, s.deal, rules.confirm, rules, seed, except);
            double product = 1;
            int parties = 0;
            for (int i : s.deal.party)
                if (i >= 0) {
                    const Gain gain = Compare(now, then, i);
                    product *= gain.mean > rules.sigmas * gain.error && gain.mean > 0 ? gain.mean : 0;
                    ++parties;
                }
            product = std::pow(product, 1.0 / parties);
            if (product > best)
                best = product, chosen = {game.rounds, s.deal, Mean(now), Mean(then)};
        }
        if (best == 0)
            return;
        Apply(game, chosen.deal);
        struck.push_back(chosen);
    }
}

std::vector<Struck> PlayWithTrades(Game& game, const TradeRules& rules, int limit, std::uint64_t seed) {
    Rng rng{seed};
    std::vector<Struck> struck;
    int seen = 0, checked = 0;
    while (!game.over() && game.rounds < limit) {
        game.playTurn();
        if (game.over() || rules.market == Market::None)
            continue;
        if (game.deals == seen && (rules.market == Market::Thumb || game.rounds < std::max(checked + 25, 2 * checked)))
            continue;
        if (rules.market == Market::Thumb)
            while (!game.over() && SwapByThumb(game, rules.traders, nullptr))
                struck.push_back({game.rounds, {}, {}, {}});
        else
            Trade(game, rules, rng, struck);
        seen = game.deals, checked = game.rounds;
    }
    return struck;
}
