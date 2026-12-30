#include "PlayerBase.hpp"
#include "GameConfig.hpp"
#include "contract.hpp"

#include <algorithm>
#include <format>
#include <spdlog/spdlog.h>
#include <tracy/Tracy.hpp>
#include <variant>

namespace poker {

std::uint8_t PlayerBase::playerCount_ = 0;

PlayerBase::PlayerBase(const std::string_view name, const config::GameConfig &gameConfig)
    : money_(static_cast<common::TMoney>(gameConfig.initialMoney)),
      playerId_(std::format("{}-{}", name.empty() ? "player" : name, playerCount_++)) {}

std::expected<void, errors::AppError> PlayerBase::NotifyEvent(const events::GameEvent &event) {
  ZoneScoped;
  if (const auto *showdown = std::get_if<events::ShowdownResult>(&event)) {
    ASSERT(showdown->stateSnapshot != nullptr, "showdown stateSnapshot must not be null");
    const auto isCurrentPlayer = [this](const std::string_view snapshotId) { return snapshotId == playerId_; };
    const auto matchingSnapshot = std::ranges::find_if(showdown->playersSnapshot, isCurrentPlayer, &PlayerSnapshot::id);
    const common::TMoney winnings = (matchingSnapshot != showdown->playersSnapshot.end()) ? matchingSnapshot->moneyWon : 0;

    ASSERT(winnings == roundWinnings_, "player snapshot winnings == member roundWinnings_");

    SPDLOG_DEBUG("showdown_event_received player_id={} pot={} winnings={} player_total_money={}", playerId_,
                 showdown->stateSnapshot->pot, winnings, money_);
  }
  return {};
}

void PlayerBase::DealCards(const std::pair<Card, Card> cards) { holeCards_ = cards; }

bool PlayerBase::TakeMoney(const common::TMoney amountToTake) {
  if (amountToTake > money_) {
    return false;
  }
  money_ -= amountToTake;
  return true;
}

void PlayerBase::AddMoney(const common::TMoney amountToAdd) { money_ += amountToAdd; }

bool PlayerBase::HasMoney(const common::TMoney amount) const { return amount <= money_; }

bool PlayerBase::SetCurrentBet(const common::TMoney newCurrentBet) {
  currentBet_ = std::min(newCurrentBet, money_);
  return newCurrentBet <= money_;
}

void PlayerBase::ResetRoundState() {
  holeCards_.reset();
  roundWinnings_ = 0;
  currentBet_ = 0;
  totalPotContribution_ = 0;
  foldedRound_ = false;
}

PlayerSnapshot PlayerBase::GetSnapshot() const {
  return PlayerSnapshot{
      .id = playerId_,
      .moneyWon = roundWinnings_,
      .totalPotContribution = totalPotContribution_,
      .foldedRound = foldedRound_,
  };
}

}
