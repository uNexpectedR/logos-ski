#pragma once
// Logos Ski's rules on gamekit: the same run as qml/game.js had, in integers, so a recorded run
// replays to the same score on every machine and in the WebAssembly verifier.
//
// Units: a position is in 1/3840 px and a speed is in 1/64 px/s, so at 60 ticks a second a speed
// is exactly the distance covered in one tick. Times are in ticks.
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "game.h"

namespace ski {

constexpr int kRulesVersion = 1;
constexpr int kTickHz = 60;
constexpr int64_t kPx = 3840;       // one px, as a position
constexpr int64_t kV = 64;          // one px/s, as a speed
// The slope is the same for everyone; the view scales it. (It used to be the window's size, and a
// window of 1000 px or more had a second path.)
constexpr int64_t kW = 1200 * kPx, kH = 720 * kPx;
constexpr int64_t kSkierScreenY = 245 * kPx;
constexpr int64_t kPathW = 216 * kPx;

// ── How hard it is. Change any of these and bump kRulesVersion: a recorded run only replays under
// the rules it was played with. (The README says which way each one goes.)
constexpr int64_t kAgentFrom = 450, kOpsFrom = 1400;    // metres at which each chaser appears
constexpr int64_t kAgentGain = 48, kOpsGain = 110;      // px/s each gains on you when you have no boost
constexpr int64_t kAgentSide = 170, kOpsSide = 320;     // px/s each can follow you sideways
constexpr int64_t kBandGap = 720;                       // px between stretches of slope: smaller = more of everything
constexpr int64_t kLambdaPercent = 45, kBigPercent = 30;// a stretch has a lambda; a lambda is a big one
constexpr int64_t kEmptyPercent = 40;                   // a patch of forest has no trees
constexpr int64_t kSmallReach = 26, kBigReach = 51;     // px from which you catch a lambda
constexpr int64_t kSmallBoost = 144, kBigBoost = 372;   // ticks of boost (60 a second)
constexpr int64_t kBoostSpeed = 260;                    // px/s a boost adds
constexpr int64_t kSmallPts = 100, kBigPts = 500;

// Inputs: these bits. kStop ends the run where it is; the score counts.
constexpr int kLeft = 1, kRight = 2, kUp = 4, kDown = 8, kHop = 16, kDash = 32, kStop = 64;
constexpr int kInputMax = 127;

struct Params {
    int64_t goal = 0;             // proven lambdas that win the run; 0 = no win, ski until you're caught
    int64_t maxTicks = 20 * 60 * kTickHz;
    nlohmann::json toJson() const;
    static bool fromJson(const nlohmann::json& j, Params& out);
};

struct Tree { int64_t x, y, scale; };                   // scale in 1/100
struct Lambda { int64_t x, y; bool big; };
struct Pile { int64_t x, y, scale; };
struct Ramp { int64_t x, y; bool spent; };
struct Chaser { bool on = false; int64_t x = 0, y = 0; };
struct Pick { int64_t x, y; bool big; int64_t tick; };  // for the view's "+100"

class Game : public gk::Game {
public:
    Game(const std::string& seedHex, const Params& p);
    std::string step(int input, const std::vector<int64_t>& digests) override;
    int64_t tick() const override { return t_; }
    bool over() const override { return over_; }
    bool won() const override { return won_; }
    std::string why() const override { return why_; }
    int64_t chunks() const override { return chunks_; }
    const std::vector<gk::Queued>& queue() const override { return queue_; }
    uint32_t stateHash32() const override;
    nlohmann::json summary() const override;

    int64_t metres() const { return travel / (8 * kPx); }
    int64_t score() const { return metres() + bonus; }  // a lambda's points count once its proof is in
    int64_t pending() const;

    Params p;
    gk::Rng rng;
    int64_t skierX = kW / 2, vx = 0, speed = 150 * kV, travel = 0, bonus = 0;
    bool crashed = false;
    int64_t crashT = 0, invuln = 0, air = 0, airMax = 0, evadeT = 0, evadeCd = 0, evadeDir = 1, boostT = 0;
    int64_t gates[2] = {0, 0};
    int64_t spawnAt = 0;
    std::vector<Tree> trees;
    std::vector<Lambda> lambdas;
    std::vector<Pile> piles;
    std::vector<Ramp> ramps;
    Chaser agent, ops;
    std::vector<Pick> picks;
    int input = 0, lastInput = 0;

private:
    int64_t t_ = 0, chunks_ = 0;
    bool over_ = false, won_ = false;
    std::string why_;
    std::vector<gk::Queued> queue_;
    std::vector<int64_t> points_;     // what each queued lambda is worth

    struct Span { int64_t x0, x1; };
    int64_t rnd(int64_t n) { return rng.below(n); }
    bool chance(int64_t percent) { return rng.below(100) < percent; }
    void prime();
    void steer();
    void evade();
    void launch(int64_t ticks) { air = airMax = ticks; }
    void driftGates();
    std::vector<Span> forestSpans() const;
    void placeCluster(int64_t x0, int64_t x1, int64_t y0, int64_t y1, int64_t count);
    void placeBonus(int64_t lane, int64_t y, bool big);
    void layBand(int64_t y, int64_t depth);
    void spawn();
    void cull();
    bool spotFree(int64_t x, int64_t y, int64_t rad) const;
    void moveChaser(Chaser& c, int64_t lateral, int64_t extra);
    void collide();
    void end(const std::string& why) { over_ = true; why_ = why; vx = 0; }
};

gk::Spec spec();

}
