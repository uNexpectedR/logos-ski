#include "logos_ski_core_impl.h"
#include "delivery_scores.h"
#include "ski_host.h"

struct LogosSkiCorePrivate { std::unique_ptr<gk::Host> host; };

LogosSkiCoreImpl::LogosSkiCoreImpl() : d(new LogosSkiCorePrivate) {
    d->host = ski::makeHost([this] { return instancePersistencePath(); }, [] { return gk::deliveryTransport("logos_ski_core"); });
}
LogosSkiCoreImpl::~LogosSkiCoreImpl() { delete d; }

std::string LogosSkiCoreImpl::snapshot() { return d->host->snapshot(); }
std::string LogosSkiCoreImpl::newGame(const std::string& optionsJson) { return d->host->newGame(optionsJson); }
std::string LogosSkiCoreImpl::frame(const std::string& gameId, const std::string& inputJson) { return d->host->frame(gameId, inputJson); }
std::string LogosSkiCoreImpl::abandon(const std::string& gameId) { return d->host->abandon(gameId); }
std::string LogosSkiCoreImpl::record(const std::string& gameId) { return d->host->record(gameId); }
std::string LogosSkiCoreImpl::checkRecord(const std::string& seedHex, const std::string& recordJson) { return d->host->checkRecord(seedHex, recordJson); }
std::string LogosSkiCoreImpl::postScore(const std::string& gameId) { return d->host->postScore(gameId); }
std::string LogosSkiCoreImpl::leaderboard() { return d->host->leaderboard(10); }
std::string LogosSkiCoreImpl::nickname() { return d->host->nickname(); }
std::string LogosSkiCoreImpl::setNickname(const std::string& name) { return d->host->setNickname(name); }
