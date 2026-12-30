#pragma once

namespace poker::constants {

constexpr int suitCount = 4;
constexpr int rankCount = 13;
constexpr int handCardCount = 7;
constexpr int communityCardCount = handCardCount - 2;
constexpr int deckSize = suitCount * rankCount;

}
