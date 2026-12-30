#pragma once
#include "Constants.hpp"
#include "contract.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>
namespace poker {

enum class Suit : std::uint8_t { Unassigned = 0, Spades, Clubs, Diamond, Hearts };

std::ostream &operator<<(std::ostream &o, Suit s);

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

std::ostream &operator<<(std::ostream &o, Rank r);

struct Card {
  Suit suit{};
  Rank rank{};

  constexpr bool operator==(const Card &other) const = default;
  constexpr std::uint8_t ToIdx() const;
  static constexpr const Card &CardAtIdx(std::size_t cardIndex);
  static constexpr const std::array<Card, constants::N_deck_size> &AllCards();
};

namespace detail {

consteval std::array<Card, constants::N_deck_size> GenerateCards() {
  constexpr auto makeCardAtIdx = [](const std::size_t cardIndex) {
    const auto suit = static_cast<Suit>((cardIndex / constants::N_rank_count) + 1);
    const auto rank = static_cast<Rank>((cardIndex % constants::N_rank_count) + 1);
    return Card{suit, rank};
  };

  std::array<Card, constants::N_deck_size> generatedCards{};
  for (std::size_t cardIndex = 0; cardIndex < generatedCards.size(); ++cardIndex) {
    generatedCards[cardIndex] = makeCardAtIdx(cardIndex);
  }
  return generatedCards;
}

inline constexpr std::array<Card, constants::N_deck_size> kAllCards = GenerateCards();

} // namespace detail

inline constexpr std::uint8_t Card::ToIdx() const {
  constexpr auto isValidSuit = [](const Suit value) { return value >= Suit::Spades && value <= Suit::Hearts; };
  constexpr auto isValidRank = [](const Rank value) { return value >= Rank::Ace && value <= Rank::King; };
  if !consteval {
    PRECOND(isValidSuit(suit), static_cast<int>(suit));
    PRECOND(isValidRank(rank), static_cast<int>(rank));
  }
  const int suitIndex = static_cast<int>(suit) - 1;
  const int rankIndex = static_cast<int>(rank) - 1;
  return static_cast<std::uint8_t>((suitIndex * constants::N_rank_count) + rankIndex);
}

inline constexpr const Card &Card::CardAtIdx(const std::size_t cardIndex) {
  if !consteval {
    PRECOND(cardIndex < constants::N_deck_size, cardIndex);
  }
  return detail::kAllCards[cardIndex];
}

inline constexpr const std::array<Card, constants::N_deck_size> &Card::AllCards() { return detail::kAllCards; }

static_assert(Card::AllCards().size() == constants::N_deck_size);
static_assert(Card::CardAtIdx(0) == Card{Suit::Spades, Rank::Ace});
static_assert(Card::CardAtIdx(constants::N_deck_size - 1) == Card{Suit::Hearts, Rank::King});
static_assert(Card::CardAtIdx(0).ToIdx() == 0);
static_assert(Card::CardAtIdx(constants::N_deck_size - 1).ToIdx() == constants::N_deck_size - 1);

std::ostream &operator<<(std::ostream &o, Card c);

} // namespace poker