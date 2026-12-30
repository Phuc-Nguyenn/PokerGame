#pragma once

#include "Card.hpp"
#include "Constants.hpp"
#include "Error.hpp"

#include <array>
#include <cstdint>
#include <expected>
#include <random>
#include <utility>

namespace poker {

class Deck {
public:
  Deck();
  Deck(const Deck &) = delete;
  Deck &operator=(const Deck &) = delete;
  Deck(Deck &&) = delete;
  Deck &operator=(Deck &&) = delete;

  std::expected<std::pair<Card, Card>, errors::AppError> DealTwoCards();
  std::expected<Card, errors::AppError> DrawRandomCard();
  void Reset();
  std::uint8_t GetNumCardsLeft() const;

private:
  std::array<Card, constants::deckSize> cards_{Card::AllCards()};
  std::uint8_t numCardsLeft_{static_cast<std::uint8_t>(constants::deckSize)};
  std::random_device randomDevice_{};
  std::mt19937 generator_;
};

}
