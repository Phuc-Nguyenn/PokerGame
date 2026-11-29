#include <gtest/gtest.h>

#include "Card.hpp"
#include "Evaluator/Evaluator.hpp"

#include <algorithm>
#include <array>
#include <random>
#include <vector>

namespace {

using poker::Card;
using poker::Rank;
using poker::Suit;
using poker::evaluator::Evaluator;
using poker::evaluator::GetCategory;
using poker::evaluator::HandCategory;

constexpr Card C(Rank r, Suit s) { return Card{s, r}; }

std::uint32_t BruteForceEval5(const std::array<Card, 5> &h) {
  const bool flush = (h[0].suit == h[1].suit) && (h[1].suit == h[2].suit) && (h[2].suit == h[3].suit) && (h[3].suit == h[4].suit);

  std::array<int, 5> r{};
  for (int i = 0; i < 5; ++i)
    r[i] = poker::evaluator::RankToIndex(h[i].rank);

  if (!flush)
    return poker::evaluator::Eval5NoFlush(r);

  std::ranges::sort(r, std::greater<>{});
  const bool wheel = (r[0] == 12 && r[1] == 3 && r[2] == 2 && r[3] == 1 && r[4] == 0);
  if (r[0] - r[4] == 4 || wheel) {
    const std::uint32_t top = wheel ? 3u : static_cast<std::uint32_t>(r[0]);
    return (static_cast<std::uint32_t>(HandCategory::StraightFlush) << 20) | (top << 16);
  }

  std::uint32_t s = static_cast<std::uint32_t>(HandCategory::Flush) << 20;
  for (int i = 0; i < 5; ++i)
    s |= static_cast<std::uint32_t>(r[i]) << (16 - 4 * i);
  return s;
}

std::uint32_t BruteForceEval7(const std::array<Card, 7> &cards) {
  std::uint32_t best = 0;
  for (int a = 0; a < 7; ++a) {
    for (int b = a + 1; b < 7; ++b) {
      std::array<Card, 5> h{};
      int n = 0;
      for (int i = 0; i < 7; ++i) {
        if (i != a && i != b)
          h[n++] = cards[i];
      }
      best = std::max(best, BruteForceEval5(h));
    }
  }
  return best;
}

void CollectQuinaryHashes(int pos, int left, std::array<std::uint8_t, 13> &q, std::vector<bool> &seen, int &count) {
  if (pos == 13) {
    if (left != 0)
      return;
    const int h = poker::evaluator::HashNQuinaryK(q.data(), 13, 7);
    ASSERT_GE(h, 0);
    ASSERT_LT(h, poker::evaluator::N_no_flush_table_size);
    ASSERT_FALSE(seen[h]) << "Duplicate quinary hash at " << h;
    seen[h] = true;
    ++count;
    return;
  }
  for (int c = 0; c <= std::min(4, left); ++c) {
    q[pos] = static_cast<std::uint8_t>(c);
    CollectQuinaryHashes(pos + 1, left - c, q, seen, count);
  }
  q[pos] = 0;
}

} // namespace

TEST(TestEvaluator, QuinaryHashIsBijectionOnAll49205Tuples) {
  std::array<std::uint8_t, 13> q{};
  std::vector<bool> seen(poker::evaluator::N_no_flush_table_size, false);
  int count = 0;
  CollectQuinaryHashes(0, 7, q, seen, count);
  EXPECT_EQ(count, poker::evaluator::N_no_flush_table_size);
}

TEST(TestEvaluator, CategoryOrderingFromHighCardToStraightFlush) {
  const std::array<Card, 7> highCard = {
      C(Rank::Ace, Suit::Spades), C(Rank::King, Suit::Clubs),   C(Rank::Queen, Suit::Diamond), C(Rank::Jack, Suit::Hearts),
      C(Rank::Nine, Suit::Spades), C(Rank::Seven, Suit::Clubs), C(Rank::Two, Suit::Diamond),
  };
  const std::array<Card, 7> onePair = {
      C(Rank::Ace, Suit::Spades), C(Rank::Ace, Suit::Clubs),    C(Rank::King, Suit::Diamond), C(Rank::Queen, Suit::Hearts),
      C(Rank::Nine, Suit::Spades), C(Rank::Seven, Suit::Clubs), C(Rank::Two, Suit::Diamond),
  };
  const std::array<Card, 7> twoPair = {
      C(Rank::Ace, Suit::Spades), C(Rank::Ace, Suit::Clubs),   C(Rank::King, Suit::Diamond), C(Rank::King, Suit::Hearts),
      C(Rank::Nine, Suit::Spades), C(Rank::Seven, Suit::Clubs), C(Rank::Two, Suit::Diamond),
  };
  const std::array<Card, 7> trips = {
      C(Rank::Ace, Suit::Spades), C(Rank::Ace, Suit::Clubs),    C(Rank::Ace, Suit::Diamond), C(Rank::King, Suit::Hearts),
      C(Rank::Nine, Suit::Spades), C(Rank::Seven, Suit::Clubs), C(Rank::Two, Suit::Diamond),
  };
  const std::array<Card, 7> straight = {
      C(Rank::Ten, Suit::Spades), C(Rank::Nine, Suit::Clubs),   C(Rank::Eight, Suit::Diamond), C(Rank::Seven, Suit::Hearts),
      C(Rank::Six, Suit::Spades), C(Rank::Two, Suit::Clubs),    C(Rank::Three, Suit::Diamond),
  };
  const std::array<Card, 7> flush = {
      C(Rank::Ace, Suit::Hearts), C(Rank::Jack, Suit::Hearts),  C(Rank::Nine, Suit::Hearts), C(Rank::Six, Suit::Hearts),
      C(Rank::Two, Suit::Hearts), C(Rank::King, Suit::Clubs),   C(Rank::Queen, Suit::Diamond),
  };
  const std::array<Card, 7> fullHouse = {
      C(Rank::King, Suit::Spades), C(Rank::King, Suit::Clubs),  C(Rank::King, Suit::Diamond), C(Rank::Two, Suit::Hearts),
      C(Rank::Two, Suit::Spades),  C(Rank::Nine, Suit::Clubs),  C(Rank::Seven, Suit::Diamond),
  };
  const std::array<Card, 7> quads = {
      C(Rank::Five, Suit::Spades), C(Rank::Five, Suit::Clubs),  C(Rank::Five, Suit::Diamond), C(Rank::Five, Suit::Hearts),
      C(Rank::Ace, Suit::Spades),  C(Rank::King, Suit::Clubs),  C(Rank::Two, Suit::Diamond),
  };
  const std::array<Card, 7> straightFlush = {
      C(Rank::Nine, Suit::Spades), C(Rank::Eight, Suit::Spades), C(Rank::Seven, Suit::Spades), C(Rank::Six, Suit::Spades),
      C(Rank::Five, Suit::Spades), C(Rank::Ace, Suit::Clubs),    C(Rank::King, Suit::Diamond),
  };

  const auto sHigh = Evaluator::Evaluate7(highCard);
  const auto sPair = Evaluator::Evaluate7(onePair);
  const auto sTwoPair = Evaluator::Evaluate7(twoPair);
  const auto sTrips = Evaluator::Evaluate7(trips);
  const auto sStraight = Evaluator::Evaluate7(straight);
  const auto sFlush = Evaluator::Evaluate7(flush);
  const auto sFullHouse = Evaluator::Evaluate7(fullHouse);
  const auto sQuads = Evaluator::Evaluate7(quads);
  const auto sSF = Evaluator::Evaluate7(straightFlush);

  EXPECT_EQ(GetCategory(sHigh), HandCategory::HighCard);
  EXPECT_EQ(GetCategory(sPair), HandCategory::Pair);
  EXPECT_EQ(GetCategory(sTwoPair), HandCategory::TwoPair);
  EXPECT_EQ(GetCategory(sTrips), HandCategory::Trips);
  EXPECT_EQ(GetCategory(sStraight), HandCategory::Straight);
  EXPECT_EQ(GetCategory(sFlush), HandCategory::Flush);
  EXPECT_EQ(GetCategory(sFullHouse), HandCategory::FullHouse);
  EXPECT_EQ(GetCategory(sQuads), HandCategory::Quads);
  EXPECT_EQ(GetCategory(sSF), HandCategory::StraightFlush);

  EXPECT_LT(sHigh, sPair);
  EXPECT_LT(sPair, sTwoPair);
  EXPECT_LT(sTwoPair, sTrips);
  EXPECT_LT(sTrips, sStraight);
  EXPECT_LT(sStraight, sFlush);
  EXPECT_LT(sFlush, sFullHouse);
  EXPECT_LT(sFullHouse, sQuads);
  EXPECT_LT(sQuads, sSF);
}

TEST(TestEvaluator, WheelStraightAndSteelWheelAndRoyalFlush) {
  const std::array<Card, 7> wheel = {
      C(Rank::Ace, Suit::Spades),  C(Rank::Two, Suit::Clubs),    C(Rank::Three, Suit::Diamond), C(Rank::Four, Suit::Hearts),
      C(Rank::Five, Suit::Spades), C(Rank::Nine, Suit::Clubs),   C(Rank::King, Suit::Diamond),
  };
  const std::array<Card, 7> sixHighStraight = {
      C(Rank::Two, Suit::Spades),  C(Rank::Three, Suit::Clubs),  C(Rank::Four, Suit::Diamond), C(Rank::Five, Suit::Hearts),
      C(Rank::Six, Suit::Spades),  C(Rank::Nine, Suit::Clubs),   C(Rank::King, Suit::Diamond),
  };
  const std::array<Card, 7> steelWheel = {
      C(Rank::Ace, Suit::Clubs),   C(Rank::Two, Suit::Clubs),    C(Rank::Three, Suit::Clubs), C(Rank::Four, Suit::Clubs),
      C(Rank::Five, Suit::Clubs),  C(Rank::King, Suit::Clubs),   C(Rank::Queen, Suit::Diamond),
  };
  const std::array<Card, 7> royalFlush = {
      C(Rank::Ace, Suit::Hearts),  C(Rank::King, Suit::Hearts),  C(Rank::Queen, Suit::Hearts), C(Rank::Jack, Suit::Hearts),
      C(Rank::Ten, Suit::Hearts),  C(Rank::Two, Suit::Hearts),   C(Rank::Three, Suit::Spades),
  };

  const auto sWheel = Evaluator::Evaluate7(wheel);
  const auto sSixHigh = Evaluator::Evaluate7(sixHighStraight);
  const auto sSteelWheel = Evaluator::Evaluate7(steelWheel);
  const auto sRoyal = Evaluator::Evaluate7(royalFlush);

  EXPECT_EQ(GetCategory(sWheel), HandCategory::Straight);
  EXPECT_LT(sWheel, sSixHigh);

  // 6 suited cards with A,K,5,4,3,2 of Clubs must still detect the 5-high straight flush over A-high flush.
  EXPECT_EQ(GetCategory(sSteelWheel), HandCategory::StraightFlush);
  EXPECT_EQ(GetCategory(sRoyal), HandCategory::StraightFlush);
  EXPECT_LT(sSteelWheel, sRoyal);
}

TEST(TestEvaluator, HoleAndCommunityOverloadAndSplitPotEquality) {
  const std::vector<Card> board = {
      C(Rank::Ace, Suit::Spades),  C(Rank::King, Suit::Clubs), C(Rank::Queen, Suit::Diamond),
      C(Rank::Jack, Suit::Hearts), C(Rank::Ten, Suit::Spades),
  };

  const std::pair<Card, Card> p1{C(Rank::Two, Suit::Clubs), C(Rank::Three, Suit::Diamond)};
  const std::pair<Card, Card> p2{C(Rank::Seven, Suit::Hearts), C(Rank::Eight, Suit::Clubs)};

  EXPECT_EQ(Evaluator::Evaluate7(p1, board), Evaluator::Evaluate7(p2, board));
  EXPECT_EQ(GetCategory(Evaluator::Evaluate7(p1, board)), HandCategory::Straight);
}

TEST(TestEvaluator, MatchesBruteForceAcrossRandom7CardHands) {
  std::array<Card, 52> deck{};
  int idx = 0;
  for (int s = 1; s <= 4; ++s) {
    for (int r = 1; r <= 13; ++r) {
      deck[idx++] = Card{static_cast<Suit>(s), static_cast<Rank>(r)};
    }
  }

  std::mt19937 rng(42);
  for (int trial = 0; trial < 2000; ++trial) {
    std::shuffle(deck.begin(), deck.end(), rng);
    std::array<Card, 7> hand{};
    std::copy_n(deck.begin(), 7, hand.begin());
    ASSERT_EQ(Evaluator::Evaluate7(hand), BruteForceEval7(hand)) << "Mismatch on trial " << trial;
  }
}

#ifndef NDEBUG
TEST(TestEvaluator, ContractViolationsThrowOnInvalidInputs) {
  const std::vector<Card> tooFew = {C(Rank::Ace, Suit::Spades), C(Rank::King, Suit::Clubs)};
  EXPECT_THROW((void)Evaluator::Evaluate7(tooFew), contract::exception);

  const std::array<Card, 7> unassignedRank = {
      C(Rank::Unassigned, Suit::Spades), C(Rank::King, Suit::Clubs),   C(Rank::Queen, Suit::Diamond), C(Rank::Jack, Suit::Hearts),
      C(Rank::Nine, Suit::Spades),       C(Rank::Seven, Suit::Clubs),  C(Rank::Two, Suit::Diamond),
  };
  EXPECT_THROW((void)Evaluator::Evaluate7(unassignedRank), contract::exception);

  const std::array<Card, 7> duplicateCard = {
      C(Rank::Ace, Suit::Spades),  C(Rank::Ace, Suit::Spades),   C(Rank::Queen, Suit::Diamond), C(Rank::Jack, Suit::Hearts),
      C(Rank::Nine, Suit::Spades), C(Rank::Seven, Suit::Clubs),  C(Rank::Two, Suit::Diamond),
  };
  EXPECT_THROW((void)Evaluator::Evaluate7(duplicateCard), contract::exception);
}
#endif
