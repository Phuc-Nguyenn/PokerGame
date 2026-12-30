#pragma once

#include "Card.hpp"
#include "Constants.hpp"
#include "contract.hpp"

#include <cstdint>

namespace poker::evaluator::common
{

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

// Maps poker::Rank to 0..12 ordered by strength (Two = 0, ..., King = 11, Ace = 12).
inline constexpr int RankToIndex(const Rank rank) {
  if !consteval {
    PRECOND(rank >= Rank::Ace && rank <= Rank::King, std::format("rank=[{}]", static_cast<int>(rank)));
  }
  const int rankIndex = rank == Rank::Ace ? 12 : static_cast<int>(rank) - 2;
  if !consteval {
    POSTCOND(rankIndex >= 0 && rankIndex < constants::N_rank_count, std::format("idx=[{}] rank=[{}]", rankIndex, static_cast<int>(rank)));
  }
  return rankIndex;
}

// Maps poker::Suit to 0..3 (Spades = 0, Clubs = 1, Diamond = 2, Hearts = 3).
inline constexpr int SuitToIndex(const Suit suit) {
  if !consteval {
    PRECOND(suit >= Suit::Spades && suit <= Suit::Hearts, std::format("suit=[{}]", static_cast<int>(suit)));
  }
  const int suitIndex = static_cast<int>(suit) - 1;
  if !consteval {
    POSTCOND(suitIndex >= 0 && suitIndex < constants::N_suit_count, std::format("idx=[{}] suit=[{}]", suitIndex, static_cast<int>(suit)));
  }
  return suitIndex;
}

inline HandCategory GetCategory(std::uint32_t score) {
  const auto category = static_cast<HandCategory>(score >> 20);
  POSTCOND(category >= HandCategory::HighCard && category <= HandCategory::StraightFlush, static_cast<int>(category));
  return category;
}

} // namespace poker::evaluator::common
