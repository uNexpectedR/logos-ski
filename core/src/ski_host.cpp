#include "ski_host.h"
#include "ski.h"

using nlohmann::json;

namespace ski {

std::unique_ptr<gk::Host> makeHost(std::function<std::string()> dataDir, std::function<std::unique_ptr<gk::ScoreTransport>()> transport) {
    gk::HostConfig c;
    c.dataDir = std::move(dataDir);
    c.scoreTransport = std::move(transport);
    c.spec = spec();
    c.envPrefix = "SKI";
    c.defaultParams = Params().toJson();
    c.input = [](const json& in) {
        if (!in.is_object() || in.empty()) return -1;
        int v = 0;
        auto bit = [&](const char* k, int b) { if (in.contains(k) && in[k].is_boolean() && in[k].get<bool>()) v |= b; };
        bit("left", kLeft); bit("right", kRight); bit("up", kUp); bit("down", kDown); bit("hop", kHop); bit("shift", kDash); bit("stop", kStop);
        return v;
    };
    // The fields qml/draw.js reads, in px and seconds, as qml/game.js used to keep them.
    c.picture = [](const gk::Game& gg, json& out) {
        const Game& g = static_cast<const Game&>(gg);
        auto px = [](int64_t v) { return (double)v / kPx; };
        auto s = [](int64_t t) { return (double)t / kTickHz; };
        json trees = json::array(), lambdas = json::array(), piles = json::array(), ramps = json::array(), floaters = json::array();
        for (const auto& o : g.trees) trees.push_back({{"x", px(o.x)}, {"y", px(o.y)}, {"scale", o.scale / 100.0}});
        for (const auto& o : g.lambdas) lambdas.push_back({{"x", px(o.x)}, {"y", px(o.y)}, {"kind", o.big ? "big" : "small"}});
        for (const auto& o : g.piles) piles.push_back({{"x", px(o.x)}, {"y", px(o.y)}, {"scale", o.scale / 100.0}});
        for (const auto& o : g.ramps) ramps.push_back({{"x", px(o.x)}, {"y", px(o.y)}});
        for (const auto& k : g.picks) {
            const double age = s(g.tick() - k.tick);
            if (age < 1.15) floaters.push_back({{"x", px(k.x)}, {"y", px(k.y)}, {"text", k.big ? "+500" : "+100"}, {"life", 1.15 - age}});
            if (age < 1.35) floaters.push_back({{"x", px(k.x)}, {"y", px(k.y) - 26}, {"text", "BOOST"}, {"life", 1.35 - age}});
        }
        auto chaser = [&](const Chaser& ch) { return ch.on ? json{{"x", px(ch.x)}, {"y", px(ch.y)}} : json(); };
        out["state"] = {{"mode", g.crashed ? "crash" : g.over() ? "caught" : "ski"}, {"skierX", px(g.skierX)}, {"skierScreenY", px(kSkierScreenY)},
                        {"vx", (double)g.vx / kV}, {"travel", px(g.travel)}, {"tumble", s(g.crashT) * 11}, {"invuln", s(g.invuln)},
                        {"air", s(g.air)}, {"airMax", s(g.airMax)}, {"boostT", s(g.boostT)},
                        {"obstacles", trees}, {"bonuses", lambdas}, {"piles", piles}, {"ramps", ramps}, {"floaters", floaters},
                        {"agent", chaser(g.agent)}, {"ops", chaser(g.ops)}};
        out["slope"] = {px(kW), px(kH)};
        out["score"] = g.score();
        out["pending"] = g.pending();
        out["lambdas"] = g.chunks();
    };
    return std::make_unique<gk::Host>(std::move(c));
}

}
