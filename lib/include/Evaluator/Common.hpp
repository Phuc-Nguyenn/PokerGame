#pragma once

#include "Card.hpp"
#include "Constants.hpp"
#include "contract.hpp"

#include <cstdint>
#include <format>

namespace poker::evaluator::common {

// Score = category << 20 | tiebreak ranks packed 4 bits each.
enum class HandCategory : std::uint8_t {
  HighCard = 0,
  Pair = 1,
  TwoPair = 2,
  Trips = 3,
  Straight = 4,
  Flush = 5,
  FullHouse = 6,
  Quads = 7,
  StraightFlush = 8,
};

inline constexpr int RankToIndex(const Rank rank) {
  constexpr auto isValidRank = [](const Rank value) { return value >= Rank::Ace && value <= Rank::King; };
  constexpr auto isValidRankIndex = [](const int value) { return value >= 0 && value < constants::rankCount; };
  if !consteval {
    PRECOND(isValidRank(rank), std::format("rank=[{}]", static_cast<int>(rank)));
  }
  const int rankIndex = rank == Rank::Ace ? 12 : static_cast<int>(rank) - 2;
  if !consteval {
    POSTCOND(isValidRankIndex(rankIndex), std::format("idx=[{}] rank=[{}]", rankIndex, static_cast<int>(rank)));
  }
  return rankIndex;
}

inline constexpr int SuitToIndex(const Suit suit) {
  constexpr auto isValidSuit = [](const Suit value) { return value >= Suit::Spades && value <= Suit::Hearts; };
  constexpr auto isValidSuitIndex = [](const int value) { return value >= 0 && value < constants::suitCount; };
  if !consteval {
    PRECOND(isValidSuit(suit), std::format("suit=[{}]", static_cast<int>(suit)));
  }
  const int suitIndex = static_cast<int>(suit) - 1;
  if !consteval {
    POSTCOND(isValidSuitIndex(suitIndex), std::format("idx=[{}] suit=[{}]", suitIndex, static_cast<int>(suit)));
  }
  return suitIndex;
}

inline HandCategory GetCategory(const std::uint32_t score) {
  constexpr auto isValidCategory = [](const HandCategory value) {
    return value >= HandCategory::HighCard && value <= HandCategory::StraightFlush;
  };
  const auto category = static_cast<HandCategory>(score >> 20);
  POSTCOND(isValidCategory(category), static_cast<int>(category));
  return category;
}

}
