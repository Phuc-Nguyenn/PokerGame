#pragma once

#include "Common.hpp"
#include "Deck.hpp"
#include "Error.hpp"
#include "Event.hpp"
#include "GameConfig.hpp"
#include "PlayerBase.hpp"
#include "Types.hpp"

#include <cstdint>
#include <expected>
#include <utility>
#include <vector>

namespace poker {

template <types::EngineTraits TraitsType> class PokerEngine {
  using Evaluator = typename TraitsType::Evaluator;

public:
  PokerEngine(types::PlayerContainer &players, const config::GameConfig &config) : players_(players), config_(config) {}

  std::expected<void, errors::AppError> Start();

private:
  void ReserveBuffers();

  std::expected<void, errors::AppError> DealHoleCards();

  std::expected<void, errors::AppError> DoBettingRound();

  std::expected<void, errors::AppError> DealCommunityCards(int numOfCards);

  std::expected<void, errors::AppError> ShowDown();

  void ClearAndReset();

  static std::expected<common::Action, errors::AppError> IsValidAction(const PlayerBase &player, const common::Action &action,
                                                                       const common::RoundState &state, const config::GameConfig &config);

  std::expected<void, errors::AppError> PostBlinds();

  void DoAction(PlayerBase &player, const common::Action &action);

  std::uint32_t EvaluatePlayerHand(const PlayerBase *player) const;

  void NextStage();

  types::PlayerIdx PlayerSmallBlind() const;
  types::PlayerIdx PlayerBigBlind() const;
  types::PlayerIdx PlayerUnderTheGun() const;

  types::PlayerIdx dealerIndex_{};
  Deck deck_;

  types::PlayerContainer &players_;
  const config::GameConfig &config_;

  common::RoundState state_{};

  std::vector<common::TMoney> potContributionTiers_{};
  types::PlayerPtrContainer eligiblePlayers_{};
  std::vector<std::uint32_t> evaluatedHands_{};
  types::PlayerSnapshotContainer showdownSnapshots_{};
};

}

#include "PokerEngine.tpp"
