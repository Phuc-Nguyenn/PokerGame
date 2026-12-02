#pragma once

#include "Card.hpp"
#include "NDArray.hpp"
#include "contract.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <tracy/Tracy.hpp>
#include <utility>

namespace poker::evaluator {

/*
  // based on https://github.com/HenryRLee/PokerHandEvaluator/blob/develop/Documentation/Algorithm.md#chapter2

 Problem: HashNQuinaryKSum

 Input: integer n, integer k, an (n+1)-bit quinary with the sum of all bits
  equal to k

 Output: the position of the quinary in the lexicographical ordering of all
  (n+1)-bit quinaries with sum of all bits equal to k
*/

constexpr int N_suit_count = 4;
constexpr int N_rank_count = 13;
constexpr int N_hand_card_count = 7;
constexpr int N_no_flush_table_size = 49205;
constexpr int N_flush_table_size = 1 << N_rank_count; // 8192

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

// dp[l][n][k] where
//  l = most significant bit value, max is N_suit_count
//  n = number of trailing 0 bits, max is N_rank_count
//  k = sum of remaining bits, max is N_hand_card_count

using dparray = types::NDArray<int, N_suit_count + 1, N_rank_count + 1, N_hand_card_count + 1>;

constexpr dparray InitDp() {
  dparray dp_{};

  for (int k = 0; k <= N_hand_card_count; k++)
    dp_[1][1][k] = (k <= 4);
  for (int n = 2; n <= N_rank_count; ++n) {
    dp_[1][n][1] = n;
    dp_[1][n][0] = 1;
  }
  for (int i = 2; i <= N_rank_count; ++i)
    for (int j = 2; j <= N_hand_card_count; ++j)
      for (int d = 0; d <= 4 && j - d >= 0; ++d)
        dp_[1][i][j] += dp_[1][i - 1][j - d];

  for (int l = 2; l <= N_suit_count; ++l)
    for (int i = 1; i <= N_rank_count; ++i)
      for (int j = 0; j <= N_hand_card_count; ++j)
        dp_[l][i][j] = dp_[l - 1][i][j] + (j >= l - 1 ? dp_[1][i][j - l + 1] : 0);
  return dp_;
}

constexpr inline dparray dp = InitDp();
static_assert(dp[1][13][7] == N_no_flush_table_size);

inline int HashNQuinaryK(const std::uint8_t q[], int N, int K) {
  ZoneScoped;
  PRECOND(q != nullptr, "q=[nullptr]");
  PRECOND(N > 0 && N <= N_rank_count, std::format("n=[{}] max_n=[{}]", N, N_rank_count));
  PRECOND(K >= 0 && K <= N_hand_card_count, std::format("k=[{}] max_k=[{}]", K, N_hand_card_count));

  int sum = 0;
  for (int i = 0; i < N; i++) {
    PRECOND(q[i] <= N_suit_count, q[i]);
    sum += dp[q[i]][N - i - 1][K];
    K -= q[i];
    if (K <= 0)
      break;
  }

  POSTCOND(sum >= 0, sum);
  return sum;
}

// Maps poker::Rank to 0..12 ordered by strength (Two = 0, ..., King = 11, Ace = 12).
inline int RankToIndex(Rank r) {
  PRECOND(r >= Rank::Ace && r <= Rank::King, std::format("rank=[{}]", static_cast<int>(r)));
  const int idx = r == Rank::Ace ? 12 : static_cast<int>(r) - 2;
  POSTCOND(idx >= 0 && idx < N_rank_count, std::format("idx=[{}] rank=[{}]", idx, static_cast<int>(r)));
  return idx;
}

// Maps poker::Suit to 0..3 (Spades = 0, Clubs = 1, Diamond = 2, Hearts = 3).
inline int SuitToIndex(Suit s) {
  PRECOND(s >= Suit::Spades && s <= Suit::Hearts, std::format("suit=[{}]", static_cast<int>(s)));
  const int idx = static_cast<int>(s) - 1;
  POSTCOND(idx >= 0 && idx < N_suit_count, std::format("idx=[{}] suit=[{}]", idx, static_cast<int>(s)));
  return idx;
}

inline HandCategory GetCategory(std::uint32_t score) {
  const auto category = static_cast<HandCategory>(score >> 20);
  POSTCOND(category >= HandCategory::HighCard && category <= HandCategory::StraightFlush, static_cast<int>(category));
  return category;
}

std::uint32_t Eval5NoFlush(std::span<const int, 5> r);
std::uint32_t BestOf7NoFlush(std::span<const int, N_hand_card_count> r);

class Evaluator {
public:
  Evaluator();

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

} // namespace poker::evaluator
