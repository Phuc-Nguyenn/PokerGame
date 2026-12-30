#include "Deck.hpp"
#include "contract.hpp"

#include <format>
#include <tracy/Tracy.hpp>
#include <utility>

namespace poker {

Deck::Deck() : generator_{randomDevice_()} {}

void Deck::Reset() { numCardsLeft_ = static_cast<std::uint8_t>(constants::deckSize); }

std::uint8_t Deck::GetNumCardsLeft() const { return numCardsLeft_; }

std::expected<std::pair<Card, Card>, errors::AppError> Deck::DealTwoCards() {
  ZoneScoped;
  return DrawRandomCard().and_then([this](const Card firstCard) {
    return DrawRandomCard().transform([firstCard](const Card secondCard) { return std::pair<Card, Card>{firstCard, secondCard}; });
  });
}

std::expected<Card, errors::AppError> Deck::DrawRandomCard() {
  ZoneScoped;
  PRECOND(numCardsLeft_ <= constants::deckSize, numCardsLeft_);

  if (numCardsLeft_ == 0) {
    return std::unexpected(
        errors::AppError(errors::SimError::NoCardsLeft, std::format("cannot draw card from empty deck. cards_left=[{}]", numCardsLeft_)));
  }

  std::uniform_int_distribution<int> distribution(0, static_cast<int>(numCardsLeft_) - 1);
  const int randomIndex = distribution(generator_);
  const int swapIndex = static_cast<int>(numCardsLeft_) - 1;

  std::swap(cards_[static_cast<std::size_t>(randomIndex)], cards_[static_cast<std::size_t>(swapIndex)]);
  --numCardsLeft_;
  return cards_[numCardsLeft_];
}

}
