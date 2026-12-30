#pragma once

#include "Card.hpp"
#include "NDArray.hpp"
#include "contract.hpp"
#include "Constants.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <tracy/Tracy.hpp>
#include <utility>

namespace poker::evaluator::dp_hash {

/*
  // based on https://github.com/HenryRLee/PokerHandEvaluator/blob/develop/Documentation/Algorithm.md#chapter2

 Problem: HashNQuinaryKSum

 Input: integer n, integer k, an (n+1)-bit quinary with the sum of all bits
  equal to k

 Output: the position of the quinary in the lexicographical ordering of all
  (n+1)-bit quinaries with sum of all bits equal to k
*/

constexpr int N_no_flush_table_size = 49205;
constexpr int N_flush_table_size = 1 << constants::N_rank_count; // 8192

// dp[l][n][k] where
//  l = most significant bit value, max is constants::N_suit_count
//  n = number of trailing 0 bits, max is constants::N_rank_count
//  k = sum of remaining bits, max is constants::N_hand_card_count

using dparray = types::NDArray<int, constants::N_suit_count + 1, constants::N_rank_count + 1, constants::N_hand_card_count + 1>;

constexpr dparray InitDp() {
  dparray dpTable{};

  for (int remainingSum = 0; remainingSum <= constants::N_hand_card_count; remainingSum++)
    dpTable[1][1][remainingSum] = (remainingSum <= 4);
  for (int rankCount = 2; rankCount <= constants::N_rank_count; ++rankCount) {
    dpTable[1][rankCount][1] = rankCount;
    dpTable[1][rankCount][0] = 1;
  }
  for (int rankCount = 2; rankCount <= constants::N_rank_count; ++rankCount)
    for (int remainingSum = 2; remainingSum <= constants::N_hand_card_count; ++remainingSum)
      for (int digit = 0; digit <= 4 && remainingSum - digit >= 0; ++digit)
        dpTable[1][rankCount][remainingSum] += dpTable[1][rankCount - 1][remainingSum - digit];

  for (int leadingDigit = 2; leadingDigit <= constants::N_suit_count; ++leadingDigit)
    for (int rankCount = 1; rankCount <= constants::N_rank_count; ++rankCount)
      for (int remainingSum = 0; remainingSum <= constants::N_hand_card_count; ++remainingSum)
        dpTable[leadingDigit][rankCount][remainingSum] =
            dpTable[leadingDigit - 1][rankCount][remainingSum] +
            (remainingSum >= leadingDigit - 1 ? dpTable[1][rankCount][remainingSum - leadingDigit + 1] : 0);
  return dpTable;
}

constexpr inline dparray dp = InitDp();
static_assert(dp[1][13][7] == N_no_flush_table_size);

inline int HashNQuinaryK(const std::uint8_t rankCounts[], int rankCount, int remainingCards) {
  ZoneScoped;
  PRECOND(rankCounts != nullptr, "rankCounts=[nullptr]");
  PRECOND(rankCount > 0 && rankCount <= constants::N_rank_count, std::format("n=[{}] max_n=[{}]", rankCount, constants::N_rank_count));
  PRECOND(remainingCards >= 0 && remainingCards <= constants::N_hand_card_count, std::format("k=[{}] max_k=[{}]", remainingCards, constants::N_hand_card_count));

  int sum = 0;
  for (int rankIndex = 0; rankIndex < rankCount; rankIndex++) {
    PRECOND(rankCounts[rankIndex] <= constants::N_suit_count, rankCounts[rankIndex]);
    sum += dp[rankCounts[rankIndex]][rankCount - rankIndex - 1][remainingCards];
    remainingCards -= rankCounts[rankIndex];
    if (remainingCards <= 0)
      break;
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
    std::array<std::uint32_t, N_no_flush_table_size> noFlush{};
    std::array<std::uint32_t, N_flush_table_size> flush{};
    Tables();
  };

  static const Tables &GetTables();
};

} // namespace poker::evaluator::dp_hash
