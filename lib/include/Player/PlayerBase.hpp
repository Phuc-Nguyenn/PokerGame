#pragma once

#include "Card.hpp"
#include "Common.hpp"
#include "Error.hpp"
#include "Event.hpp"
#include "Types.hpp"
#include "contract.hpp"

#include <boost/asio/any_io_executor.hpp>
#include <cstdint>
#include <expected>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>

namespace poker {

namespace config {
struct GameConfig;
}

class PlayerBase {
public:
  PlayerBase(std::string_view name, const config::GameConfig &gameConfig);
  virtual ~PlayerBase() = default;

  virtual std::expected<common::Action, errors::AppError> PromptNextAction(const common::RoundState &state) = 0;

  virtual std::expected<void, errors::AppError> Connect(boost::asio::any_io_executor executor) = 0;

  virtual std::expected<void, errors::AppError> NotifyEvent(const events::GameEvent &event);

  template <int CardIndex> std::optional<Card> GetCard() const {
    static_assert(CardIndex == 0 || CardIndex == 1, "Player has two cards.");

    if (!holeCards_.has_value()) {
      return std::nullopt;
    }

    if constexpr (CardIndex == 0) {
      return holeCards_->first;
    } else {
      return holeCards_->second;
    }
  }

  void DealCards(std::pair<Card, Card> cards);

  const std::string &GetPlayerId() const { return playerId_; }
  void SetPlayerId(const std::string_view playerId) { playerId_ = playerId; }

  common::TMoney GetMoney() const { return money_; }
  void SetMoney(const common::TMoney money) { money_ = money; }
  bool TakeMoney(common::TMoney amountToTake);
  void AddMoney(common::TMoney amountToAdd);
  bool HasMoney(common::TMoney amount) const;
  common::TMoney GetCurrentBet() const { return currentBet_; }
  bool SetCurrentBet(common::TMoney newCurrentBet);
  common::TMoney GetTotalPotContribution() const { return totalPotContribution_; }
  void SetTotalPotContribution(const common::TMoney amount) { totalPotContribution_ = amount; }
  void AddToPotContribution(const common::TMoney amountToAdd) { totalPotContribution_ += amountToAdd; }
  common::TMoney GetRoundWinnings() const { return roundWinnings_; }
  void SetRoundWinnings(const common::TMoney amount) { roundWinnings_ = amount; }
  void AddRoundWinnings(const common::TMoney amountToAdd) { roundWinnings_ += amountToAdd; }

  bool Folded() const { return foldedRound_; }
  void SetFolded(const bool folded) { foldedRound_ = folded; }
  void FoldRound() { foldedRound_ = true; }

  void ResetRoundState();
  PlayerSnapshot GetSnapshot() const;

private:
  std::optional<std::pair<Card, Card>> holeCards_{};
  common::TMoney money_{0};
  common::TMoney roundWinnings_{0};

  std::string playerId_{"unset_name"};
  common::TMoney currentBet_{0};
  common::TMoney totalPotContribution_{0};

  bool foldedRound_{false};

  static std::uint8_t playerCount_;
};

template <typename Callback>
  requires std::invocable<Callback &, PlayerBase &> &&
           std::same_as<std::invoke_result_t<Callback &, PlayerBase &>, std::expected<void, errors::AppError>>
std::expected<void, errors::AppError> ForEachPlayer(types::PlayerContainer &players, Callback &&callback,
                                                    const types::PlayerIdx startFrom = 0, const bool skipFolded = false) {
  constexpr auto shouldVisitPlayer = [](const bool shouldSkipFolded, const PlayerBase &player) {
    return !shouldSkipFolded || !player.Folded();
  };

  ASSERT(!players.empty(), players.size());
  ASSERT(startFrom < players.size(), std::format("start_from=[{}] players_size=[{}]", startFrom, players.size()));

  const types::PlayerIdx playerCount = players.size();
  for (const types::PlayerIdx offset : std::views::iota(types::PlayerIdx{0}, playerCount)) {
    const types::PlayerIdx playerIndex = (startFrom + offset) % playerCount;
    const auto &player = players.at(playerIndex);
    ASSERT(player != nullptr, std::format("player {} is null", playerIndex));

    if (shouldVisitPlayer(skipFolded, *player)) {
      if (const auto result = callback(*player); !result.has_value()) {
        return std::unexpected(result.error());
      }
    }
  }
  return {};
}

}
