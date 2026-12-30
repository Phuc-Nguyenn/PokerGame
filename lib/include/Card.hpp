#pragma once

#include "Constants.hpp"
#include "contract.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <ranges>

namespace poker {

enum class Suit : std::uint8_t { Unassigned = 0, Spades, Clubs, Diamond, Hearts };

std::ostream &operator<<(std::ostream &output, Suit suit);

enum class Rank : std::uint8_t {
  Unassigned = 0,
  Ace = 1,
  Two = 2,
  Three = 3,
  Four = 4,
  Five = 5,
  Six = 6,
  Seven = 7,
  Eight = 8,
  Nine = 9,
  Ten = 10,
  Jack = 11,
  Queen = 12,
  King = 13
};

std::ostream &operator<<(std::ostream &output, Rank rank);

struct Card {
  Suit suit{};
  Rank rank{};

  constexpr bool operator==(const Card &other) const = default;
  constexpr std::uint8_t ToIdx() const;
  static constexpr const Card &CardAtIdx(std::size_t cardIndex);
  static constexpr const std::array<Card, constants::deckSize> &AllCards();
};

namespace detail {

consteval std::array<Card, constants::deckSize> GenerateCards() {
  constexpr auto makeCardAtIdx = [](const std::size_t cardIndex) {
    const auto suit = static_cast<Suit>((cardIndex / constants::rankCount) + 1);
    const auto rank = static_cast<Rank>((cardIndex % constants::rankCount) + 1);
    return Card{suit, rank};
  };

  std::array<Card, constants::deckSize> generatedCards{};
  for (const auto [cardIndex, card] : std::views::enumerate(generatedCards)) {
    card = makeCardAtIdx(static_cast<std::size_t>(cardIndex));
  }
  return generatedCards;
}

inline constexpr std::array<Card, constants::deckSize> allCards = GenerateCards();

}

inline constexpr std::uint8_t Card::ToIdx() const {
  constexpr auto isValidSuit = [](const Suit value) { return value >= Suit::Spades && value <= Suit::Hearts; };
  constexpr auto isValidRank = [](const Rank value) { return value >= Rank::Ace && value <= Rank::King; };
  if !consteval {
    PRECOND(isValidSuit(suit), static_cast<int>(suit));
    PRECOND(isValidRank(rank), static_cast<int>(rank));
  }
  const int suitIndex = static_cast<int>(suit) - 1;
  const int rankIndex = static_cast<int>(rank) - 1;
  return static_cast<std::uint8_t>((suitIndex * constants::rankCount) + rankIndex);
}

inline constexpr const Card &Card::CardAtIdx(const std::size_t cardIndex) {
  if !consteval {
    PRECOND(cardIndex < constants::deckSize, cardIndex);
  }
  return detail::allCards[cardIndex];
}

inline constexpr const std::array<Card, constants::deckSize> &Card::AllCards() { return detail::allCards; }

static_assert(Card::AllCards().size() == constants::deckSize);
static_assert(Card::CardAtIdx(0) == Card{Suit::Spades, Rank::Ace});
static_assert(Card::CardAtIdx(constants::deckSize - 1) == Card{Suit::Hearts, Rank::King});
static_assert(Card::CardAtIdx(0).ToIdx() == 0);
static_assert(Card::CardAtIdx(constants::deckSize - 1).ToIdx() == constants::deckSize - 1);

std::ostream &operator<<(std::ostream &output, Card card);

}
