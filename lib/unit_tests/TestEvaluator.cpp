#include <gtest/gtest.h>

#include "Card.hpp"
#include "Constants.hpp"
#include "Evaluator/EvaluatorDpHash.hpp"
#include "Evaluator/EvaluatorLutHash.hpp"
#include "Types.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using Hand7 = std::array<poker::Card, poker::constants::handCardCount>;

constexpr poker::Rank CharToRank(const char rankChar) {
  switch (rankChar) {
  case '2':
    return poker::Rank::Two;
  case '3':
    return poker::Rank::Three;
  case '4':
    return poker::Rank::Four;
  case '5':
    return poker::Rank::Five;
  case '6':
    return poker::Rank::Six;
  case '7':
    return poker::Rank::Seven;
  case '8':
    return poker::Rank::Eight;
  case '9':
    return poker::Rank::Nine;
  case 'T':
    return poker::Rank::Ten;
  case 'J':
    return poker::Rank::Jack;
  case 'Q':
    return poker::Rank::Queen;
  case 'K':
    return poker::Rank::King;
  case 'A':
    return poker::Rank::Ace;
  default:
    return poker::Rank::Unassigned;
  }
}

constexpr poker::Suit SuitFromIndex(const std::size_t slotIndex) {
  return static_cast<poker::Suit>((slotIndex % poker::constants::suitCount) + 1);
}

constexpr poker::Card MakeCard(const char rankChar, const poker::Suit suit) { return poker::Card{suit, CharToRank(rankChar)}; }

constexpr Hand7 MakeOffsuitHand(const std::string_view ranks7) {
  std::array<poker::Rank, poker::constants::handCardCount> ranks{};
  for (const auto [cardIndex, rank] : std::views::enumerate(ranks)) {
    rank = CharToRank(ranks7[static_cast<std::size_t>(cardIndex)]);
  }
  std::ranges::sort(ranks);

  Hand7 hand{};
  for (const auto [cardIndex, card] : std::views::enumerate(hand)) {
    const auto unsignedIndex = static_cast<std::size_t>(cardIndex);
    card = poker::Card{SuitFromIndex(unsignedIndex), ranks[unsignedIndex]};
  }
  return hand;
}

constexpr Hand7 MakeSuitedHand(const std::string_view suitedRanks, const std::string_view offRanks,
                               const poker::Suit flushSuit = poker::Suit::Spades) {
  Hand7 hand{};
  std::size_t slotIndex = 0;
  for (const char rankChar : suitedRanks) {
    hand[slotIndex++] = MakeCard(rankChar, flushSuit);
  }
  const auto flushIndex = static_cast<std::size_t>(flushSuit) - 1;
  for (const auto [offIndex, rankChar] : std::views::enumerate(offRanks)) {
    hand[slotIndex++] = MakeCard(rankChar, SuitFromIndex(flushIndex + 1 + static_cast<std::size_t>(offIndex)));
  }
  return hand;
}

template <poker::types::Evaluator EvaluatorType> class TestEvaluator : public ::testing::Test {
protected:
  static auto Evaluate(const Hand7 &cards) { return EvaluatorType::Evaluate(std::span<const poker::Card>{cards}); }

  static auto EvaluateSplit(const std::pair<poker::Card, poker::Card> &holeCards,
                            const std::array<poker::Card, poker::constants::communityCardCount> &communityCards) {
    return EvaluatorType::Evaluate(holeCards, std::span<const poker::Card>{communityCards});
  }
};

TYPED_TEST_SUITE_P(TestEvaluator);

TYPED_TEST_P(TestEvaluator, OrdersHandsCorrectly) {
  const std::vector<Hand7> orderedHands{
      MakeOffsuitHand("9875432"),
      MakeOffsuitHand("9876432"),
      MakeOffsuitHand("T875432"),
      MakeOffsuitHand("AKQ9732"),
      MakeOffsuitHand("AKQ9832"),
      MakeOffsuitHand("AKQJ932"),
      MakeOffsuitHand("2275439"),
      MakeOffsuitHand("2285439"),
      MakeOffsuitHand("22AKQ43"),
      MakeOffsuitHand("3375429"),
      MakeOffsuitHand("AAKQ932"),
      MakeOffsuitHand("AAKQJ32"),
      MakeOffsuitHand("3322647"),
      MakeOffsuitHand("332264A"),
      MakeOffsuitHand("4422753"),
      MakeOffsuitHand("4433752"),
      MakeOffsuitHand("AAKK234"),
      MakeOffsuitHand("AAKKQ32"),
      MakeOffsuitHand("2225437"),
      MakeOffsuitHand("2226437"),
      MakeOffsuitHand("222AK43"),
      MakeOffsuitHand("3336427"),
      MakeOffsuitHand("AAAKJ32"),
      MakeOffsuitHand("AAAKQ32"),
      MakeOffsuitHand("A543298"),
      MakeOffsuitHand("654329T"),
      MakeOffsuitHand("7654392"),
      MakeOffsuitHand("TJQKA23"),
      MakeSuitedHand("75432", "KA"),
      MakeSuitedHand("76432", "KA"),
      MakeSuitedHand("85432", "KA"),
      MakeSuitedHand("AKQJ8", "23"),
      MakeSuitedHand("AKQJ9", "23"),
      MakeOffsuitHand("2223345"),
      MakeOffsuitHand("222AA45"),
      MakeOffsuitHand("3332245"),
      MakeOffsuitHand("AAAQQ32"),
      MakeOffsuitHand("AAAKK32"),
      MakeOffsuitHand("2222345"),
      MakeOffsuitHand("222234A"),
      MakeOffsuitHand("3333245"),
      MakeOffsuitHand("AAAAQ32"),
      MakeOffsuitHand("AAAAK32"),
      MakeSuitedHand("A5432", "KQ"),
      MakeSuitedHand("65432", "KQ"),
      MakeSuitedHand("98765", "AQ"),
      MakeSuitedHand("KQJT9", "23"),
      MakeSuitedHand("AKQJT", "23"),
  };

  using ScoreType = decltype(this->Evaluate(orderedHands.front()));
  std::vector<ScoreType> scores;
  std::vector<ScoreType> splitScores;
  scores.reserve(orderedHands.size());
  splitScores.reserve(orderedHands.size());

  const auto evaluateHand = [this](const Hand7 &hand) { return this->Evaluate(hand); };
  const auto evaluateSplitHand = [this](const Hand7 &hand) {
    return this->EvaluateSplit({hand[0], hand[1]}, {hand[2], hand[3], hand[4], hand[5], hand[6]});
  };
  std::ranges::transform(orderedHands, std::back_inserter(scores), evaluateHand);
  std::ranges::transform(orderedHands, std::back_inserter(splitScores), evaluateSplitHand);

  for (const std::size_t handIndex : std::views::iota(std::size_t{1}, orderedHands.size())) {
    SCOPED_TRACE(handIndex);
    EXPECT_LT(scores[handIndex - 1], scores[handIndex]);
    EXPECT_LT(splitScores[handIndex - 1], splitScores[handIndex]);
  }
}

TYPED_TEST_P(TestEvaluator, EquivalentHandsHaveSameScore) {
  const std::vector<std::vector<Hand7>> equivalentGroups{
      {
          MakeOffsuitHand("AKQJ932"),
          MakeOffsuitHand("AKQJ982"),
          MakeOffsuitHand("AKQJ975"),
          Hand7{
              MakeCard('A', poker::Suit::Spades),
              MakeCard('K', poker::Suit::Spades),
              MakeCard('Q', poker::Suit::Spades),
              MakeCard('J', poker::Suit::Spades),
              MakeCard('9', poker::Suit::Clubs),
              MakeCard('3', poker::Suit::Diamond),
              MakeCard('2', poker::Suit::Hearts),
          },
      },
      {
          MakeOffsuitHand("AAKQJ32"),
          MakeOffsuitHand("AAKQJ84"),
          MakeOffsuitHand("AAKQJ97"),
      },
      {
          MakeOffsuitHand("AAKKQ32"),
          MakeOffsuitHand("AAKKQJ4"),
          MakeOffsuitHand("AAKKQQ2"),
          MakeOffsuitHand("AAKKQ99"),
      },
      {
          MakeOffsuitHand("AAAKQ32"),
          MakeOffsuitHand("AAAKQJ4"),
          MakeOffsuitHand("AAAKQ98"),
      },
      {
          MakeOffsuitHand("AKQJT32"),
          MakeOffsuitHand("AKQJTAK"),
          MakeOffsuitHand("AKQJT98"),
          MakeOffsuitHand("AKQJTAA"),
      },
      {
          MakeOffsuitHand("A5432KQ"),
          MakeOffsuitHand("A5432A5"),
          MakeOffsuitHand("A543222"),
      },
      {
          MakeSuitedHand("AKQJ9", "23", poker::Suit::Spades),
          MakeSuitedHand("AKQJ9", "23", poker::Suit::Clubs),
          MakeSuitedHand("AKQJ9", "23", poker::Suit::Diamond),
          MakeSuitedHand("AKQJ9", "23", poker::Suit::Hearts),
          MakeSuitedHand("AKQJ9", "AK", poker::Suit::Spades),
          MakeSuitedHand("AKQJ92", "3", poker::Suit::Spades),
          MakeSuitedHand("AKQJ932", "", poker::Suit::Spades),
      },
      {
          MakeOffsuitHand("AAAKK32"),
          MakeOffsuitHand("AAAKKK2"),
          MakeOffsuitHand("AAAKKQQ"),
          MakeOffsuitHand("AAAKK98"),
      },
      {
          MakeOffsuitHand("AAAAK32"),
          MakeOffsuitHand("AAAAKKQ"),
          MakeOffsuitHand("AAAAKKK"),
          MakeOffsuitHand("AAAAKQQ"),
      },
      {
          MakeSuitedHand("98765", "AK", poker::Suit::Spades),
          MakeSuitedHand("98765", "AK", poker::Suit::Clubs),
          MakeSuitedHand("98765", "AK", poker::Suit::Diamond),
          MakeSuitedHand("98765", "AK", poker::Suit::Hearts),
          MakeSuitedHand("987652", "A", poker::Suit::Spades),
          MakeSuitedHand("9876532", "", poker::Suit::Spades),
          MakeSuitedHand("9876543", "", poker::Suit::Spades),
      },
      {
          MakeSuitedHand("AKQJT", "23", poker::Suit::Spades),
          MakeSuitedHand("AKQJT", "23", poker::Suit::Clubs),
          MakeSuitedHand("AKQJT", "23", poker::Suit::Diamond),
          MakeSuitedHand("AKQJT", "23", poker::Suit::Hearts),
          MakeSuitedHand("AKQJT98", "", poker::Suit::Spades),
      },
  };

  for (const auto [groupIndex, group] : std::views::enumerate(equivalentGroups)) {
    SCOPED_TRACE(groupIndex);
    const auto expectedScore = this->Evaluate(group.front());

    for (const auto [handIndex, hand] : std::views::enumerate(group)) {
      SCOPED_TRACE(handIndex);
      EXPECT_EQ(this->Evaluate(hand), expectedScore);
    }

    Hand7 reversed = group.front();
    std::ranges::reverse(reversed);
    EXPECT_EQ(this->Evaluate(reversed), expectedScore);

    Hand7 rotated = group.front();
    for (const std::size_t rotationIndex : std::views::iota(std::size_t{0}, rotated.size())) {
      SCOPED_TRACE(rotationIndex);
      EXPECT_EQ(this->Evaluate(rotated), expectedScore);
      EXPECT_EQ(this->EvaluateSplit({rotated[0], rotated[1]}, {rotated[2], rotated[3], rotated[4], rotated[5], rotated[6]}), expectedScore);
      std::ranges::rotate(rotated, rotated.begin() + 1);
    }
  }
}

REGISTER_TYPED_TEST_SUITE_P(TestEvaluator, OrdersHandsCorrectly, EquivalentHandsHaveSameScore);

using EvaluatorTypes = ::testing::Types<poker::evaluator::dp_hash::EvaluatorDpHash, poker::evaluator::lut_hash::EvaluatorLutHash>;

INSTANTIATE_TYPED_TEST_SUITE_P(DefaultEvaluator, TestEvaluator, EvaluatorTypes);

}
