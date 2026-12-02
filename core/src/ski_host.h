#pragma once
// Logos Ski's module surface on gk::Host. Plain C++: the Basecamp module, the tests and the
// screenshot harness share it.
#include <functional>
#include <memory>
#include "host.h"

namespace ski {
std::unique_ptr<gk::Host> makeHost(std::function<std::string()> dataDir = nullptr,
                                   std::function<std::unique_ptr<gk::ScoreTransport>()> transport = nullptr);
}
