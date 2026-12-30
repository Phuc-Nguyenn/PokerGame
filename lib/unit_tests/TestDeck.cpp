#include <gtest/gtest.h>

#include <set>

#include "Card.hpp"
#include "Constants.hpp"
#include "Deck.hpp"
#include "Error.hpp"

TEST(TestDeck, DeckGetIthCardInDeckReturnsTheIthIteratorForANewDeck) {
  for (int i = 0; i < poker::DECK_SIZE; ++i) {
    poker::Deck deck;
    auto it = deck.GetNthCardInDeck(deck.deck_, i);
    ASSERT_EQ(std::distance(deck.deck_.begin(), it), i);
  }
}

TEST(TestDeck, DeckStartsAtFull52AndResetsTo52) {
  poker::Deck deck;

  deck.numCardsLeft_ = 0;
  deck.Reset();
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::DECK_SIZE);
}

TEST(TestDeck, DeckResetMakesAllCardsInDeck) {
  poker::Deck deck;

  std::ignore = deck.DealTwoCards();
  std::ignore = deck.DrawRandomCard();

  deck.Reset();

  ASSERT_EQ(deck.GetNumCardsLeft(), poker::DECK_SIZE);
  for (const auto &card : deck.deck_) {
    ASSERT_TRUE(card.inDeck);
  }
}

TEST(TestDeck, DealingTwoCardsRemovesTwoFromDeck) {
  poker::Deck deck;

  std::ignore = deck.DealTwoCards();
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::DECK_SIZE - 2);
  std::ignore = deck.DealTwoCards();
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::DECK_SIZE - 4);
}

TEST(TestDeck, DrawingSingleRandomCardRemovesOneFromDeck) {
  poker::Deck deck;

  std::ignore = deck.DrawRandomCard();
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::DECK_SIZE - 1);
  std::ignore = deck.DrawRandomCard();
  ASSERT_EQ(deck.GetNumCardsLeft(), poker::DECK_SIZE - 2);
}

TEST(TestDeck, DrawingSingleCards52TimesLeavesEmptyDeck) {
  /** if its not 52, then someone has changed the deck size? why did someone change the deck size?
   */
  ASSERT_EQ(poker::DECK_SIZE, 52);

  poker::Deck deck;
  for (int i = 0; i < poker::DECK_SIZE; ++i) {
    std::ignore = deck.DrawRandomCard();
  }

  ASSERT_EQ(deck.GetNumCardsLeft(), 0);

  auto result = deck.DrawRandomCard();
  ASSERT_FALSE(result.has_value());
  ASSERT_EQ(result.error().code, poker::errors::SimError::NoCardsLeft);
}

TEST(TestDeck, DrawingRandomCards52TimesAreAllDifferent) {
  poker::Deck deck;
  std::set<std::pair<poker::Rank, poker::Suit>> seen;
  for (int i = 0; i < poker::DECK_SIZE; ++i) {
    auto result = deck.DrawRandomCard();
    ASSERT_TRUE(result.has_value());
    auto card_as_pair = std::make_pair(result->rank, result->suit);
    ASSERT_FALSE(seen.contains(card_as_pair));
    seen.insert(card_as_pair);
  }
}

TEST(TestDeck, DrawingTwoCards26TimesLeavesEmptyDeck) {
  ASSERT_EQ(poker::DECK_SIZE, 52);

  poker::Deck deck;
  for (int i = 0; i < poker::DECK_SIZE / 2; ++i) {
    std::ignore = deck.DealTwoCards();
  }

  ASSERT_EQ(deck.GetNumCardsLeft(), 0);

  auto result = deck.DrawRandomCard();
  ASSERT_FALSE(result.has_value());
  ASSERT_EQ(result.error().code, poker::errors::SimError::NoCardsLeft);
}

TEST(TestDeck, AllCardsHaveValidSuitAndRankDistribution) {
  poker::Deck deck;
  std::array<int, 4> suitCounts{};
  std::array<int, 13> rankCounts{};

  for (int i = 0; i < poker::DECK_SIZE; ++i) {
    auto result = deck.DrawRandomCard();
    ASSERT_TRUE(result.has_value());
    ASSERT_GE(result->suit, poker::Suit::Spades);
    ASSERT_LE(result->suit, poker::Suit::Hearts);
    ASSERT_GE(result->rank, poker::Rank::Ace);
    ASSERT_LE(result->rank, poker::Rank::King);

    suitCounts[static_cast<int>(result->suit) - 1]++;
    rankCounts[static_cast<int>(result->rank) - 1]++;
  }

  for (int count : suitCounts) {
    ASSERT_EQ(count, 13);
  }
  for (int count : rankCounts) {
    ASSERT_EQ(count, 4);
  }
}

TEST(TestDeck, CompileTimeCardsMatchCardAtIdxAndRoundTripToIdx) {
  const auto &allCards = poker::Card::AllCards();
  ASSERT_EQ(allCards.size(), static_cast<std::size_t>(poker::constants::N_deck_size));

  std::set<std::pair<poker::Rank, poker::Suit>> seenCards;
  for (std::size_t cardIndex = 0; cardIndex < allCards.size(); ++cardIndex) {
    const poker::Card &card = poker::Card::CardAtIdx(cardIndex);
    ASSERT_EQ(card, allCards[cardIndex]);
    ASSERT_EQ(card.ToIdx(), cardIndex);
    ASSERT_GE(card.suit, poker::Suit::Spades);
    ASSERT_LE(card.suit, poker::Suit::Hearts);
    ASSERT_GE(card.rank, poker::Rank::Ace);
    ASSERT_LE(card.rank, poker::Rank::King);
    ASSERT_TRUE(seenCards.emplace(card.rank, card.suit).second);
  }
  ASSERT_EQ(seenCards.size(), static_cast<std::size_t>(poker::constants::N_deck_size));
}
