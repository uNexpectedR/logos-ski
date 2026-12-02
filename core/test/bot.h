#pragma once
// A skier that copies the run, tries each move half a second to a second ahead, and takes the best.
#include "game.h"
namespace ski {
constexpr int kBotEvery = 9;
int bot(const gk::Game& g);
}
