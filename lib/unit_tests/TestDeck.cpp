#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <ranges>
#include <set>
#include <sstream>
#include <utility>

#include "Card.hpp"
#include "Constants.hpp"
#include "Deck.hpp"
#include "Error.hpp"

TEST(TestDeck, DeckStartsAtFull52AndResetsTo52) {
  poker::Deck deck;
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::constants::deckSize);

  for ([[maybe_unused]] const int drawIndex : std::views::iota(0, poker::constants::deckSize)) {
    const auto drawnCard = deck.DrawRandomCard();
    ASSERT_TRUE(drawnCard.has_value());
  }
  ASSERT_EQ(deck.GetNumCardsLeft(), 0);

  deck.Reset();
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::constants::deckSize);
}

TEST(TestDeck, DeckResetRestoresAll52UniqueCards) {
  poker::Deck deck;

  ASSERT_TRUE(deck.DealTwoCards().has_value());
  ASSERT_TRUE(deck.DrawRandomCard().has_value());

  deck.Reset();
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::constants::deckSize);

  std::set<std::pair<poker::Rank, poker::Suit>> seenCards;
  for ([[maybe_unused]] const int drawIndex : std::views::iota(0, poker::constants::deckSize)) {
    const auto drawnCard = deck.DrawRandomCard();
    ASSERT_TRUE(drawnCard.has_value());
    ASSERT_TRUE(seenCards.emplace(drawnCard->rank, drawnCard->suit).second);
  }
  ASSERT_EQ(seenCards.size(), static_cast<std::size_t>(poker::constants::deckSize));
}

TEST(TestDeck, DealingTwoCardsRemovesTwoFromDeck) {
  poker::Deck deck;

  ASSERT_TRUE(deck.DealTwoCards().has_value());
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::constants::deckSize - 2);
  ASSERT_TRUE(deck.DealTwoCards().has_value());
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::constants::deckSize - 4);
}

TEST(TestDeck, DrawingSingleRandomCardRemovesOneFromDeck) {
  poker::Deck deck;

  ASSERT_TRUE(deck.DrawRandomCard().has_value());
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::constants::deckSize - 1);
  ASSERT_TRUE(deck.DrawRandomCard().has_value());
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::constants::deckSize - 2);
}

TEST(TestDeck, DrawingSingleCards52TimesLeavesEmptyDeck) {
  ASSERT_EQ(poker::constants::deckSize, 52);

  poker::Deck deck;
  for ([[maybe_unused]] const int drawIndex : std::views::iota(0, poker::constants::deckSize)) {
    ASSERT_TRUE(deck.DrawRandomCard().has_value());
  }

  ASSERT_EQ(deck.GetNumCardsLeft(), 0);

  const auto result = deck.DrawRandomCard();
  ASSERT_FALSE(result.has_value());
  ASSERT_EQ(result.error().code, poker::errors::SimError::NoCardsLeft);
}

TEST(TestDeck, DrawingRandomCards52TimesAreAllDifferent) {
  poker::Deck deck;
  std::set<std::pair<poker::Rank, poker::Suit>> seenCards;
  for ([[maybe_unused]] const int drawIndex : std::views::iota(0, poker::constants::deckSize)) {
    const auto result = deck.DrawRandomCard();
    ASSERT_TRUE(result.has_value());
    const auto cardKey = std::make_pair(result->rank, result->suit);
    ASSERT_FALSE(seenCards.contains(cardKey));
    seenCards.insert(cardKey);
  }
}

TEST(TestDeck, DrawingTwoCards26TimesLeavesEmptyDeck) {
  ASSERT_EQ(poker::constants::deckSize, 52);

  poker::Deck deck;
  for ([[maybe_unused]] const int dealIndex : std::views::iota(0, poker::constants::deckSize / 2)) {
    ASSERT_TRUE(deck.DealTwoCards().has_value());
  }

  ASSERT_EQ(deck.GetNumCardsLeft(), 0);

  const auto result = deck.DrawRandomCard();
  ASSERT_FALSE(result.has_value());
  ASSERT_EQ(result.error().code, poker::errors::SimError::NoCardsLeft);
}

TEST(TestDeck, AllCardsHaveValidSuitAndRankDistribution) {
  poker::Deck deck;
  std::array<int, poker::constants::suitCount> suitCounts{};
  std::array<int, poker::constants::rankCount> rankCounts{};

  for ([[maybe_unused]] const int drawIndex : std::views::iota(0, poker::constants::deckSize)) {
    const auto result = deck.DrawRandomCard();
    ASSERT_TRUE(result.has_value());
    ASSERT_GE(result->suit, poker::Suit::Spades);
    ASSERT_LE(result->suit, poker::Suit::Hearts);
    ASSERT_GE(result->rank, poker::Rank::Ace);
    ASSERT_LE(result->rank, poker::Rank::King);

    ++suitCounts[static_cast<std::size_t>(static_cast<int>(result->suit) - 1)];
    ++rankCounts[static_cast<std::size_t>(static_cast<int>(result->rank) - 1)];
  }

  const auto equalsRankCount = [](const int count) { return count == poker::constants::rankCount; };
  const auto equalsSuitCount = [](const int count) { return count == poker::constants::suitCount; };
  ASSERT_TRUE(std::ranges::all_of(suitCounts, equalsRankCount));
  ASSERT_TRUE(std::ranges::all_of(rankCounts, equalsSuitCount));
}

TEST(TestDeck, CompileTimeCardsMatchCardAtIdxAndRoundTripToIdx) {
  const auto &allCards = poker::Card::AllCards();
  ASSERT_EQ(allCards.size(), static_cast<std::size_t>(poker::constants::deckSize));

  std::set<std::pair<poker::Rank, poker::Suit>> seenCards;
  for (const auto [cardIndex, expectedCard] : std::views::enumerate(allCards)) {
    const auto unsignedIndex = static_cast<std::size_t>(cardIndex);
    const poker::Card &card = poker::Card::CardAtIdx(unsignedIndex);
    ASSERT_EQ(card, expectedCard);
    ASSERT_EQ(card.ToIdx(), unsignedIndex);
    ASSERT_GE(card.suit, poker::Suit::Spades);
    ASSERT_LE(card.suit, poker::Suit::Hearts);
    ASSERT_GE(card.rank, poker::Rank::Ace);
    ASSERT_LE(card.rank, poker::Rank::King);
    ASSERT_TRUE(seenCards.emplace(card.rank, card.suit).second);
  }
  ASSERT_EQ(seenCards.size(), static_cast<std::size_t>(poker::constants::deckSize));
}

TEST(TestDeck, SuitAndRankStreamFormatting) {
  std::ostringstream clubsStream;
  clubsStream << poker::Suit::Clubs;
  ASSERT_EQ(clubsStream.str(), "Clubs");

  std::ostringstream unassignedRankStream;
  unassignedRankStream << poker::Rank::Unassigned;
  ASSERT_EQ(unassignedRankStream.str(), "Unassigned");

  std::ostringstream aceCardStream;
  aceCardStream << poker::Card{poker::Suit::Spades, poker::Rank::Ace};
  ASSERT_EQ(aceCardStream.str(), "A of Spades");
}
