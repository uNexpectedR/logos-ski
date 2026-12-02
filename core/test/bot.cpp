#include "bot.h"
#include "ski.h"
#include <cstdlib>

namespace ski {

int bot(const gk::Game& gg) {
    const Game& g = static_cast<const Game&>(gg);
    static const int moves[] = {kDown, kDown | kLeft, kDown | kRight, kLeft, kRight, kUp, kDown | kHop, kDown | kLeft | kDash, kDown | kRight | kDash};
    int best = kDown;
    int64_t bestV = INT64_MIN;
    for (int m : moves) {
        Game c = g;
        int64_t hit = 0;
        for (int i = 0; i < 54 && !c.over(); i++) {
            if (!c.step(i < 24 ? m : (m & kDown), {}).empty()) break;
            if (c.crashed) { hit = 1; break; }
        }
        int64_t v = c.travel / kPx + c.pending() * 6 - hit * 3000 - (c.over() && !c.won() ? 9000 : 0);
        for (const Lambda& l : c.lambdas)   // lean towards the next lambda
            if (l.y > c.travel && l.y < c.travel + 500 * kPx) v += (l.big ? 260 : 130) - std::abs(l.x - c.skierX) / kPx / 4;
        if (v > bestV) { bestV = v; best = m; }
    }
    return best;
}

}
