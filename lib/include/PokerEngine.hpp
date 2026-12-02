#pragma once

#include <boost/asio/io_context.hpp>
#include <cassert>
#include <cstdint>
#include <expected>
#include <tuple>
#include <vector>

#include "Common.hpp"
#include "Deck.hpp"
#include "Error.hpp"
#include "GameConfig.hpp"
#include "PlayerBase.hpp"
#include "Types.hpp"

namespace poker {

template <typename EngineTraits> class PokerEngine {

	using Evaluator = typename EngineTraits::Evaluator;


public:
	PokerEngine(types::PlayerContainer& players, const config::GameConfig& config) : players_(players), config_(config) {};

  std::expected<void, errors::AppError> Start();

private:
  std::expected<void, errors::AppError> DealHoleCards();

  std::expected<void, errors::AppError> DoBettingRound();

  std::expected<void, errors::AppError> DealCommunityCards(std::uint8_t numOfCards);

  std::expected<void, errors::AppError> ShowDown();

  std::expected<void, errors::AppError> ClearAndReset();

  static std::expected<common::Action, errors::AppError> isValidAction(const PlayerBase &player, const common::Action &action,
                                                                       const common::RoundState &state, const config::GameConfig &config);

  std::expected<void, errors::AppError> PostBlinds();

  std::expected<void, errors::AppError> DoAction(PlayerBase &player, const common::Action &action);

  std::int32_t EvaluatePlayerHand(const PlayerBase *player);

  void NextStage() {
    auto combinePlayerContributionToPot = [this](PlayerBase &player) {
      auto playerAmount = player.GetCurrentBet();
      state_.pot += playerAmount;
      player.TakeMoney(playerAmount);
      player.AddToPotContribution(playerAmount);
      player.SetCurrentBet(0);
      return std::expected<void, errors::AppError>();
    };
    std::ignore = ForEachPlayer(players_, combinePlayerContributionToPot);

    state_.AdvanceStage();
  }

	types::PlayerIdx dealerIdx_{};
  types::PlayerIdx PlayerSmallBlind() const;
  types::PlayerIdx PlayerBigBlind() const;
  types::PlayerIdx PlayerUnderTheGun() const;
	Deck deck_;
  std::vector<Card> communityCards_;
	
	types::PlayerContainer& players_;
	const config::GameConfig& config_;
	

	common::RoundState state_{};
};

} // namespace poker

#include "PokerEngine.tpp"