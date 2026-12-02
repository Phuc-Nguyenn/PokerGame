#pragma once

#include <boost/asio/any_io_executor.hpp>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "Card.hpp"
#include "Common.hpp"
#include "Error.hpp"
#include "Event.hpp"
#include "Types.hpp"

namespace poker {

namespace config {
struct GameConfig;
} // namespace config

class PlayerBase {
public:
  PlayerBase(std::string_view name, const config::GameConfig &gameConfig);
  virtual ~PlayerBase() = default;

  /**
   * Prompts the player for the next action
   */
  virtual std::expected<common::Action, errors::AppError> PromptNextAction(common::RoundState state) = 0;

  virtual std::expected<void, errors::AppError> Connect(boost::asio::any_io_executor executor) = 0;

  virtual std::expected<void, errors::AppError> NotifyEvent(events::GameEvent event);

  template <int N> std::optional<Card> GetCard() const {
    static_assert(N == 0 || N == 1, "Player has two cards.");

    if (!holeCards_.has_value()) {
      return std::nullopt;
    }

    if constexpr (N == 0)
      return holeCards_->first;
    else if constexpr (N == 1)
      return holeCards_->second;
  }

  void dealCards(std::pair<Card, Card> cards);

  const std::string &GetPlayerId() const { return player_id_; }
  void SetPlayerId(std::string_view player_id) { player_id_ = player_id; }

  common::TMoney GetMoney() const { return money_; }
  void SetMoney(common::TMoney money) { money_ = money; }
  bool TakeMoney(common::TMoney amountToTake);
  void AddMoney(common::TMoney amountToAdd);
  bool HasMoney(common::TMoney amount) const;
  common::TMoney GetCurrentBet() const { return currentBet_; }
  bool SetCurrentBet(common::TMoney currentBet);
  common::TMoney GetTotalPotContribution() const { return totalPotContribution_; }
  void SetTotalPotContribution(common::TMoney amount) { totalPotContribution_ = amount; }
  void AddToPotContribution(common::TMoney amountToAdd) { totalPotContribution_ += amountToAdd; }
  common::TMoney GetRoundWinnings() const { return roundWinnings_; }
  void SetRoundWinnings(common::TMoney amount) { roundWinnings_ = amount; }
  void AddRoundWinnings(common::TMoney amountToAdd) { roundWinnings_ += amountToAdd; }

  bool Folded() const { return folded_round_; }
  void SetFolded(bool folded) { folded_round_ = folded; }
  void FoldRound() { folded_round_ = true; }

  void ResetRoundState();
  PlayerSnapshot GetSnapshot() const;

private:
  std::optional<std::pair<Card, Card>> holeCards_{};
  common::TMoney money_{0};
  common::TMoney roundWinnings_{0};

  std::string player_id_{"unset_name"};
  common::TMoney currentBet_{0};
  common::TMoney totalPotContribution_{0};

  bool folded_round_{false};

  static std::uint8_t playerCount_;
};

std::expected<void, errors::AppError> ForEachPlayer(types::PlayerContainer &players,
                                                    std::function<std::expected<void, errors::AppError>(PlayerBase &)> function,
                                                    const types::PlayerIdx startFrom = 0, const bool skipFolded = false);

} // namespace poker
