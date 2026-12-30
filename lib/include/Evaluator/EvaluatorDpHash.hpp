#pragma once

#include "Card.hpp"
#include "Constants.hpp"
#include "NDArray.hpp"
#include "contract.hpp"

#include <array>
#include <cstdint>
#include <format>
#include <ranges>
#include <span>
#include <tracy/Tracy.hpp>
#include <utility>

namespace poker::evaluator::dp_hash {

constexpr int noFlushTableSize = 49205;
constexpr int flushTableSize = 1 << constants::rankCount;

// dpTable[leadingDigit][trailingRankCount][remainingSum]
using DpArray = types::NDArray<int, constants::suitCount + 1, constants::rankCount + 1, constants::handCardCount + 1>;

constexpr DpArray InitDp() {
  DpArray table{};

  for (const int remainingSum : std::views::iota(0, constants::handCardCount + 1)) {
    table[1][1][remainingSum] = remainingSum <= constants::suitCount ? 1 : 0;
  }
  for (const int rankCount : std::views::iota(2, constants::rankCount + 1)) {
    table[1][rankCount][1] = rankCount;
    table[1][rankCount][0] = 1;
  }
  for (const int rankCount : std::views::iota(2, constants::rankCount + 1)) {
    for (const int remainingSum : std::views::iota(2, constants::handCardCount + 1)) {
      for (int digit = 0; digit <= constants::suitCount && remainingSum - digit >= 0; ++digit) {
        table[1][rankCount][remainingSum] += table[1][rankCount - 1][remainingSum - digit];
      }
    }
  }

  for (const int leadingDigit : std::views::iota(2, constants::suitCount + 1)) {
    for (const int rankCount : std::views::iota(1, constants::rankCount + 1)) {
      for (const int remainingSum : std::views::iota(0, constants::handCardCount + 1)) {
        table[leadingDigit][rankCount][remainingSum] =
            table[leadingDigit - 1][rankCount][remainingSum] +
            (remainingSum >= leadingDigit - 1 ? table[1][rankCount][remainingSum - leadingDigit + 1] : 0);
      }
    }
  }
  return table;
}

inline constexpr DpArray dpTable = InitDp();
static_assert(dpTable[1][constants::rankCount][constants::handCardCount] == noFlushTableSize);

inline int HashNQuinaryK(const std::span<const std::uint8_t> rankCounts, int remainingCards) {
  ZoneScoped;
  constexpr auto isValidRankCount = [](const std::size_t size) { return size > 0 && size <= constants::rankCount; };
  constexpr auto isValidRemainingCards = [](const int count) { return count >= 0 && count <= constants::handCardCount; };
  PRECOND(isValidRankCount(rankCounts.size()), std::format("n=[{}] max_n=[{}]", rankCounts.size(), constants::rankCount));
  PRECOND(isValidRemainingCards(remainingCards), std::format("k=[{}] max_k=[{}]", remainingCards, constants::handCardCount));

  const int totalRanks = static_cast<int>(rankCounts.size());
  int sum = 0;
  for (const auto [rankIndex, count] : std::views::enumerate(rankCounts)) {
    PRECOND(count <= constants::suitCount, count);
    sum += dpTable[count][totalRanks - static_cast<int>(rankIndex) - 1][remainingCards];
    remainingCards -= count;
    if (remainingCards <= 0) {
      break;
    }
  }

  POSTCOND(sum >= 0, sum);
  return sum;
}

class EvaluatorDpHash {
public:
  EvaluatorDpHash();

  static std::uint32_t Evaluate(std::span<const Card> cards);
  static std::uint32_t Evaluate(const std::pair<Card, Card> &holeCards, std::span<const Card> communityCards);

private:
  struct Tables {
    std::array<std::uint32_t, noFlushTableSize> noFlush{};
    std::array<std::uint32_t, flushTableSize> flush{};
    Tables();
  };

  static const Tables &GetTables();
};

}
