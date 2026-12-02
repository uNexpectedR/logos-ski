#include "ski.h"
#include <algorithm>

using nlohmann::json;

namespace ski {

namespace {

constexpr int64_t kEdge = 36 * kPx;

bool hits(int64_t ax, int64_t ay, int64_t bx, int64_t by, int64_t r) {
    const int64_t dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy < r * r;
}

template <class T> void dropAbove(std::vector<T>& v, int64_t limit) {
    v.erase(std::remove_if(v.begin(), v.end(), [&](const T& o) { return o.y <= limit; }), v.end());
}

}

json Params::toJson() const { return {{"goal", goal}, {"maxTicks", maxTicks}}; }

bool Params::fromJson(const json& j, Params& o) {
    if (!j.is_object()) return false;
    auto get = [&](const char* k, int64_t& v, int64_t lo, int64_t hi) {
        if (!j.contains(k)) return true;
        if (!j[k].is_number_integer()) return false;
        v = j[k].get<int64_t>();
        return v >= lo && v <= hi;
    };
    return get("goal", o.goal, 0, 200) && get("maxTicks", o.maxTicks, 1, 1000000);
}

Game::Game(const std::string& seedHex, const Params& params) : p(params) {
    rng.seed(seedHex);
    prime();
}

// The first stretch: two paths, a few trees beside them, a ramp, a small and a big lambda, piles.
void Game::prime() {
    const int64_t lo = 48 * kPx + kPathW / 2, hi = kW - 48 * kPx - kPathW / 2, minGap = kPathW + 140 * kPx;
    const int64_t room = std::max(10 * kPx, hi - lo - minGap);
    gates[0] = lo + rnd(room * 55 / 100);
    gates[1] = gates[0] + minGap;
    gates[1] += rnd(std::max(10 * kPx, hi - gates[1]));
    gates[1] = std::min(gates[1], hi);
    if (gates[1] - gates[0] < minGap) gates[0] = std::max(lo, gates[1] - minGap);
    for (const Span& s : forestSpans()) {
        const int64_t y0 = 36 * kPx + rnd(90 * kPx);
        const int64_t depth = 140 * kPx + rnd(150 * kPx);
        const int64_t n = 2 + rnd(3);
        placeCluster(s.x0, s.x1, y0, y0 + depth, n);
        if (chance(50)) placeCluster(s.x0, s.x1, y0 + depth + 24 * kPx, y0 + depth + 130 * kPx, 2);
    }
    const int64_t rampLane = gates[rnd(2)];
    const int64_t rampX = rampLane + rnd(50 * kPx) - 25 * kPx;
    const int64_t rampY = 150 * kPx + rnd(170 * kPx);
    if (spotFree(rampX, rampY, 64 * kPx)) ramps.push_back({rampX, rampY, false});
    else ramps.push_back({rampLane, rampY + 40 * kPx, false});
    const int64_t smallLane = gates[rnd(2)];
    const int64_t bigLane = gates[rnd(2)];
    const int64_t smallY = 80 * kPx + rnd(90 * kPx);
    int64_t bigY = 190 * kPx + rnd(130 * kPx);
    if (smallLane == bigLane && std::abs(bigY - smallY) < 80 * kPx) bigY = smallY + 130 * kPx;
    placeBonus(smallLane, smallY, false);
    placeBonus(bigLane, bigY, true);
    const int64_t want = 1 + rnd(3);
    for (int guard = 0; guard < 24 && (int64_t)piles.size() < want; guard++) {
        const int64_t x = 56 * kPx + rnd(kW - 112 * kPx);
        const int64_t y = 70 * kPx + rnd(260 * kPx);
        if (!spotFree(x, y, 72 * kPx)) continue;
        const int64_t scale = 70 + rnd(55);
        piles.push_back({x, y, scale});
    }
    if (piles.empty()) piles.push_back({gates[0] + 70 * kPx, 120 * kPx, 85});
    spawnAt = 160 * kPx + rnd(90 * kPx);
}

void Game::driftGates() {
    const int64_t lo = 48 * kPx + kPathW / 2, hi = kW - 48 * kPx - kPathW / 2, minGap = kPathW + 140 * kPx;
    for (int64_t& g : gates) g += rnd(70 * kPx) - 35 * kPx;
    if (gates[0] > gates[1]) std::swap(gates[0], gates[1]);
    if (gates[1] - gates[0] < minGap) gates[1] = gates[0] + minGap;
    if (gates[0] < lo) gates[0] = lo;
    if (gates[1] > hi) gates[1] = hi;
    if (gates[1] - gates[0] < minGap) gates[0] = std::max(lo, gates[1] - minGap);
}

// Where trees may stand: what the two paths leave of the slope.
std::vector<Game::Span> Game::forestSpans() const {
    std::vector<Span> out;
    int64_t cursor = kEdge;
    for (int64_t g : gates) {
        const int64_t left = g - kPathW / 2;
        if (left - cursor > 64 * kPx) out.push_back({cursor, left - 12 * kPx});
        cursor = g + kPathW / 2 + 12 * kPx;
    }
    if (kW - kEdge - cursor > 64 * kPx) out.push_back({cursor, kW - kEdge});
    return out;
}

void Game::placeCluster(int64_t x0, int64_t x1, int64_t y0, int64_t y1, int64_t count) {
    if (x1 - x0 < 28 * kPx || y1 - y0 < 28 * kPx) return;
    auto near = [&](int64_t x, int64_t y) {
        for (const Tree& t : trees) if (hits(x, y, t.x, t.y, 34 * kPx + 36 * kPx * t.scale / 100)) return true;
        for (const Lambda& l : lambdas) if (hits(x, y, l.x, l.y, (96 + (l.big ? 64 : 48)) * kPx)) return true;
        for (const Ramp& r : ramps) if (hits(x, y, r.x, r.y, (84 + 40) * kPx)) return true;
        return false;
    };
    int64_t n = 0;
    for (int64_t guard = 0; n < count && guard < count * 16; guard++) {
        const int64_t x = x0 + rnd(x1 - x0);
        const int64_t y = y0 + rnd(y1 - y0);
        if (near(x, y)) continue;
        const int64_t scale = 82 + rnd(38);
        trees.push_back({x, y, scale});
        n++;
    }
}

void Game::placeBonus(int64_t lane, int64_t y, bool big) {
    int64_t x = lane;
    for (int tries = 0; tries < 8; tries++) {
        x = std::clamp(lane + rnd(90 * kPx) - 45 * kPx, 48 * kPx, kW - 48 * kPx);
        if (spotFree(x, y, 110 * kPx)) break;
        y += 28 * kPx;
    }
    lambdas.push_back({x, y, big});
}

bool Game::spotFree(int64_t x, int64_t y, int64_t rad) const {
    for (const Tree& t : trees) if (hits(x, y, t.x, t.y, rad + 36 * kPx * t.scale / 100)) return false;
    for (const Lambda& l : lambdas) if (hits(x, y, l.x, l.y, rad + (l.big ? 64 : 48) * kPx)) return false;
    for (const Ramp& r : ramps) if (hits(x, y, r.x, r.y, rad + 40 * kPx)) return false;
    for (const Pile& o : piles) if (hits(x, y, o.x, o.y, rad + 40 * kPx)) return false;
    return true;
}

void Game::layBand(int64_t y, int64_t depth) {
    driftGates();
    const std::vector<Span> spans = forestSpans();
    for (const Span& s : spans) {
        if (chance(kEmptyPercent)) continue;
        placeCluster(s.x0, s.x1, y, y + depth, std::clamp<int64_t>((s.x1 - s.x0) / (110 * kPx), 2, 4));
    }
    if (chance(60)) {
        const int64_t gate = gates[rnd(2)], ry = y + depth * 55 / 100;
        if (spotFree(gate, ry, 70 * kPx)) ramps.push_back({gate, ry, false});
    }
    if (chance(kLambdaPercent)) {
        const int64_t lane = gates[rnd(2)];
        const int64_t x = lane + (chance(50) ? -36 : 36) * kPx, ly = y + depth * 72 / 100;
        if (spotFree(x, ly, 120 * kPx)) lambdas.push_back({x, ly, chance(kBigPercent)});
    }
    if (!spans.empty() && chance(45)) {
        const Span s = spans[(size_t)rnd((int64_t)spans.size())];
        const int64_t scale = 75 + rnd(45);
        piles.push_back({(s.x0 + s.x1) / 2, y + depth * 35 / 100, scale});
    }
}

void Game::spawn() {
    if (travel - spawnAt < kBandGap * kPx) return;
    spawnAt = travel;
    layBand(travel + kH * 92 / 100, 210 * kPx);
}

void Game::cull() {
    const int64_t limit = travel - 420 * kPx;
    dropAbove(trees, limit); dropAbove(lambdas, limit); dropAbove(piles, limit); dropAbove(ramps, limit);
    picks.erase(std::remove_if(picks.begin(), picks.end(), [&](const Pick& k) { return t_ - k.tick > 90; }), picks.end());
}

void Game::steer() {
    if (input & kLeft) vx -= 820 * kV / kTickHz;
    else if (input & kRight) vx += 820 * kV / kTickHz;
    else vx -= vx * 32 / (10 * kTickHz);
    vx = std::clamp(vx, -360 * kV, 360 * kV);
    if (input & kDown) speed += 240 * kV / kTickHz;
    else if (input & kUp) speed -= 300 * kV / kTickHz;
    else speed += 18 * kV / kTickHz;
    speed = std::clamp(speed, 70 * kV, 520 * kV);
    skierX += vx;
    if (skierX < kEdge) { skierX = kEdge; vx = 0; }
    if (skierX > kW - kEdge) { skierX = kW - kEdge; vx = 0; }
}

void Game::evade() {
    if (evadeCd > 0) evadeCd--;
    const int dash = !(input & kDash) ? 0 : (input & kLeft) ? -1 : (input & kRight) ? 1 : 0;
    if (dash && evadeCd == 0 && evadeT == 0) { evadeDir = dash; evadeT = 10; evadeCd = 27; }
    if (evadeT == 0) return;
    evadeT--;
    skierX += evadeDir * 980 * kV;
    vx = evadeDir * 340 * kV;
    if (skierX < kEdge) { skierX = kEdge; vx = 0; }
    if (skierX > kW - kEdge) { skierX = kW - kEdge; vx = 0; }
}

// A chaser gains on your own speed, not on a boost: lambdas are how you get away.
void Game::moveChaser(Chaser& c, int64_t lateral, int64_t extra) {
    c.x += std::clamp(skierX - c.x, -lateral * kV, lateral * kV);
    if (travel > c.y) c.y = std::min(travel, c.y + speed + extra * kV);
}

void Game::collide() {
    if (invuln > 0) return;
    if (air == 0) {
        for (size_t i = trees.size(); i-- > 0;) {
            if (!hits(skierX, travel, trees[i].x, trees[i].y, 22 * kPx * trees[i].scale / 100 + 10 * kPx)) continue;
            trees.erase(trees.begin() + (long)i);
            crashed = true;
            crashT = vx = airMax = boostT = 0;
            return;
        }
        for (size_t i = lambdas.size(); i-- > 0;) {
            const Lambda l = lambdas[i];
            if (!hits(skierX, travel, l.x, l.y, (l.big ? kBigReach : kSmallReach) * kPx)) continue;
            // The lambda joins the queue: its points count once its proof of work is found. (A run with
            // a goal never queues more than the goal: a win holds exactly that many.)
            if (p.goal == 0 || chunks_ + (int64_t)queue_.size() < p.goal) {
                queue_.push_back({t_, stateHash32()});
                points_.push_back(l.big ? kBigPts : kSmallPts);
            }
            boostT = std::max(boostT, l.big ? kBigBoost : kSmallBoost);
            picks.push_back({l.x, l.y, l.big, t_});
            lambdas.erase(lambdas.begin() + (long)i);
        }
        for (Ramp& r : ramps)
            if (!r.spent && hits(skierX, travel, r.x, r.y, 45 * kPx)) { r.spent = true; launch(58); break; }
    }
    if (agent.on && hits(skierX, travel, agent.x, agent.y, 26 * kPx)) return end("agent");
    if (ops.on && hits(skierX, travel, ops.x, ops.y, 40 * kPx)) end("ops");
}

std::string Game::step(int in, const std::vector<int64_t>& digests) {
    if (over_) return "the run is over";
    if (in != -1) {
        if (in < 0 || in > kInputMax) return "bad input at tick " + std::to_string(t_);
        input = in;
    }
    for (int64_t c : digests) {
        if (c != chunks_ || queue_.empty()) return "proof of lambda " + std::to_string(c) + " out of order at tick " + std::to_string(t_);
        bonus += points_.front();
        queue_.erase(queue_.begin()); points_.erase(points_.begin());
        chunks_++;
    }
    const bool hop = (input & kHop) && !(lastInput & kHop);   // a press, not a held key
    lastInput = input;
    if (p.goal > 0 && chunks_ >= p.goal) { won_ = true; end("won"); }
    else if (input & kStop) end("stopped");
    else if (crashed) {
        if (++crashT >= 63) { crashed = false; invuln = 45; speed = 100 * kV; vx = 0; }
    } else {
        if (invuln > 0) invuln--;
        steer();
        evade();
        if (hop && air == 0) launch(35);
        if (boostT > 0) boostT--;
        travel += speed + (boostT > 0 ? kBoostSpeed * kV : 0);
        spawn();
        cull();
        if (!agent.on && metres() >= kAgentFrom) agent = {true, skierX, travel - 340 * kPx};
        if (!ops.on && metres() >= kOpsFrom) ops = {true, skierX + 120 * kPx, travel - 460 * kPx};
        if (agent.on) moveChaser(agent, kAgentSide, kAgentGain);
        if (ops.on) moveChaser(ops, kOpsSide, kOpsGain);
        if (air > 0) air--;
        collide();
    }
    t_++;
    if (!over_ && t_ >= p.maxTicks) end("time");
    return "";
}

int64_t Game::pending() const {
    int64_t n = 0;
    for (int64_t v : points_) n += v;
    return n;
}

uint32_t Game::stateHash32() const {
    uint32_t h = 0x811c9dc5u;
    auto mix = [&](int64_t v) { h = (h ^ (uint32_t)v) * 16777619u; h = (h ^ (uint32_t)((uint64_t)v >> 32)) * 16777619u; };
    for (int64_t v : {t_, skierX, vx, speed, travel, bonus, (int64_t)crashed, crashT, invuln, air, airMax, evadeT, evadeCd, evadeDir, boostT,
                      gates[0], gates[1], spawnAt, chunks_, (int64_t)queue_.size(), (int64_t)input, (int64_t)lastInput,
                      (int64_t)agent.on, agent.x, agent.y, (int64_t)ops.on, ops.x, ops.y}) mix(v);
    for (uint32_t s : rng.s) mix(s);
    for (const Tree& o : trees) { mix(o.x); mix(o.y); mix(o.scale); }
    for (const Lambda& o : lambdas) { mix(o.x); mix(o.y); mix(o.big); }
    for (const Pile& o : piles) { mix(o.x); mix(o.y); mix(o.scale); }
    for (const Ramp& o : ramps) { mix(o.x); mix(o.y); mix(o.spent); }
    return h;
}

json Game::summary() const { return {{"score", score()}, {"metres", metres()}, {"bonus", bonus}, {"lambdas", chunks_}, {"lost", pending()}}; }

gk::Spec spec() {
    gk::Spec s;
    s.id = "logos-ski";
    s.rulesVersion = kRulesVersion;
    s.make = [](const std::string& seedHex, const json& params, gk::Limits& lim, std::string& why) -> std::unique_ptr<gk::Game> {
        Params p;
        if (!Params::fromJson(params, p)) { why = "bad params"; return nullptr; }
        lim.goalChunks = p.goal;
        lim.maxTicks = p.maxTicks;
        lim.tickHz = kTickHz;
        return std::make_unique<Game>(seedHex, p);
    };
    // Every finished run has a score, however it ended.
    s.score = [](const gk::Game& g, int64_t& out) {
        if (!g.over()) return false;
        out = static_cast<const Game&>(g).score();
        return true;
    };
    s.scoreUnit = "pts";
    return s;
}

}
