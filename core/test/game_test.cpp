// Logos Ski's tests: gamekit's test kit (replay, tampering, a claim, scores) with a bot, then the
// things this game does its own way. usage: game_test [games] [--show]
#include "bot.h"
#include "check.h"
#include "score.h"
#include "ski.h"
#include "ski_host.h"
#include "testkit.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sodium.h>

using namespace ski;
using nlohmann::json;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// Runs as people play them: no goal, until caught. How long they last, and what they score.
static void runs(int n) {
    const gk::Spec sp = spec();
    gk::test::Options o;
    o.bot = bot; o.botEvery = kBotEvery; o.digestTicks = 120; o.params = Params().toJson();
    for (int i = 0; i < n; i++) {
        const std::string seed = gk::test::randomSeed();
        gk::test::Played pl = gk::test::play(sp, seed, o);
        json c = gk::checkGame(sp, seed, o.params, o.pow, pl.rec, true, true);
        CHECK(c.value("ok", false) && c.value("over", false), "run %d: %s", i, c.dump().c_str());
        printf("run %d: %s after %lld s, %s, record %zu B\n", i, c.value("why", "").c_str(), (long long)(pl.ticks / kTickHz), pl.summary.dump().c_str(), pl.rec.toBin().size());
    }
}

static void rules() {
    Game g(std::string(64, 'a'), Params());
    g.trees.clear(); g.ramps.clear(); g.lambdas.clear();
    // Holding hop jumps once; pressing again after landing jumps again.
    g.step(kHop, {});
    CHECK(g.air > 0, "hop did nothing");
    while (g.air > 0) g.step(-1, {});
    g.step(-1, {});
    CHECK(g.air == 0, "a held hop jumped again");
    g.step(0, {}); g.step(kHop, {});
    CHECK(g.air > 0, "a second press did nothing");
    // A lambda's points count when its proof arrives, not before; a proof for nothing is refused.
    Game b(std::string(64, 'b'), Params());
    b.trees.clear(); b.ramps.clear(); b.lambdas = {{b.skierX, b.travel + 5 * kPx, true}};
    CHECK(!b.step(0, {0}).empty(), "a proof without a lambda was taken");
    Game d(std::string(64, 'b'), Params());
    d.trees.clear(); d.ramps.clear(); d.lambdas = {{d.skierX, d.travel + 5 * kPx, true}};
    d.step(0, {});
    CHECK(d.bonus == 0 && d.pending() == kBigPts && d.queue().size() == 1, "lambda not queued");
    CHECK(d.step(0, {0}).empty() && d.bonus == kBigPts && d.pending() == 0, "proof not counted");
    // Stopping ends the run and keeps its score.
    d.step(kStop, {});
    int64_t sc = 0;
    CHECK(d.over() && d.why() == "stopped" && spec().score(d, sc) && sc == d.score() && sc >= kBigPts, "stop");
}

static void smokeHost() {
    auto h = makeHost();
    json g = json::parse(h->newGame("{\"practice\":true,\"scored\":true}"));
    const std::string id = g.value("gameId", "");
    json f;
    for (int i = 0; i < 20; i++) f = json::parse(h->frame(id, "{\"down\":true}"));
    CHECK(f.value("ok", false) && f["state"].contains("obstacles") && f["state"]["agent"].is_null(), "frame: %s", f.dump().substr(0, 200).c_str());
    h->abandon(id);
}

int main(int argc, char** argv) {
    if (sodium_init() < 0) return 2;
    gk::test::Options o;
    o.bot = bot;
    o.botEvery = kBotEvery;
    o.games = argc > 1 ? atoi(argv[1]) : 6;
    o.show = argc > 2 && !strcmp(argv[2], "--show");
    if (const char* v = getenv("WRITE_VECTORS")) o.vectorsOut = v;
    o.params = {{"goal", 3}};            // the claim checks need a win: three proven lambdas
    o.scoreParams = Params().toJson();   // scores are for runs without a goal
    fails += gk::test::run(spec(), o);
    rules();
    runs(6);
    smokeHost();
    printf("%s (%d failures)\n", fails ? "FAILED" : "ok", fails);
    return fails ? 1 : 0;
}
