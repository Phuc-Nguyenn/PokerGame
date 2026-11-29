#include "PlayerBase.hpp"
#include "Contract.hpp"
#include "GameConfig.hpp"

#include <algorithm>
#include <format>
#include <spdlog/spdlog.h>
#include <variant>

namespace poker {

std::uint8_t PlayerBase::playerCount_ = 0;

PlayerBase::PlayerBase(std::string_view name, const config::GameConfig &gameConfig)
    : money_(static_cast<common::TMoney>(gameConfig.initial_money)),
      player_id_(std::format("{}-{}", name.empty() ? "player" : name, playerCount_++)) {}

std::expected<void, errors::AppError> PlayerBase::NotifyEvent(events::GameEvent event) {
  if (const auto *showdown = std::get_if<events::ShowdownResult>(&event)) {
    const auto me = std::ranges::find_if(showdown->playersSnapshot, [this](std::string_view id) { return id == player_id_; }, &PlayerSnapshot::id);
    const common::TMoney winnings = (me != showdown->playersSnapshot.end()) ? me->moneyWon : 0;

    ASSERT(winnings == roundWinnings_, "player snapshot winnings == member roundWinnings_");

    SPDLOG_DEBUG("showdown_event_received player_id=[{}] pot=[{}] winnings=[{}] player_total_money=[{}]", player_id_,
                 showdown->stateSnapshot.pot, winnings, money_);
  }
  return {};
}

void PlayerBase::dealCards(std::pair<Card, Card> cards) { holeCards_ = std::move(cards); }

bool PlayerBase::TakeMoney(common::TMoney amountToTake) {
  if (amountToTake > money_)
    return false;
  money_ -= amountToTake;
  return true;
}

void PlayerBase::AddMoney(common::TMoney amountToAdd) { money_ += amountToAdd; }

bool PlayerBase::HasMoney(common::TMoney amount) const { return amount <= money_; }

bool PlayerBase::SetCurrentBet(common::TMoney newCurrentBet) {
  currentBet_ = std::min(newCurrentBet, money_);
  return newCurrentBet <= money_;
}

void PlayerBase::ResetRoundState() {  
  holeCards_.reset();
  roundWinnings_ = 0;
  currentBet_ = 0;
  totalPotContribution_ = 0;
  folded_round_ = false;
}

PlayerSnapshot PlayerBase::GetSnapshot() const {
  return PlayerSnapshot{
      .id = player_id_,
      .moneyWon = roundWinnings_,
      .totalPotContribution_ = totalPotContribution_,
      .foldedRound = folded_round_,
  };
}

} // namespace poker
