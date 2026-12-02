#pragma once

#include <string>
#include "logos_module_context.h"

struct LogosSkiCorePrivate;

/**
 * LogosSkiCoreImpl - the run behind the Logos Ski view, on gamekit (the Logos game SDK).
 *
 * The view only draws and steers. This module runs the rules, records the run, proves each lambda
 * with proof of work in background threads, checks a finished run by replaying it, and keeps the
 * leaderboard (every score it receives is replayed before it is listed).
 *
 * Every method returns a JSON string.
 */
class LogosSkiCoreImpl : public LogosModuleContext
{
public:
    LogosSkiCoreImpl();
    ~LogosSkiCoreImpl() override;

    // The current run, the rules and the proof-of-work settings.
    std::string snapshot();

    // A new run (the previous one stops). {"scored": true} for the leaderboard, {"practice": true} offline.
    std::string newGame(const std::string& optionsJson);

    // Steer and get the picture: {"left", "right", "up", "down", "hop", "shift", "stop": bool}.
    std::string frame(const std::string& gameId, const std::string& inputJson);

    std::string abandon(const std::string& gameId);
    std::string record(const std::string& gameId);
    std::string checkRecord(const std::string& seedHex, const std::string& recordJson);
    std::string postScore(const std::string& gameId);
    std::string leaderboard();
    std::string nickname();
    std::string setNickname(const std::string& name);

private:
    LogosSkiCorePrivate* d;
};
