#pragma once

#include "PokerEngine.hpp"
#include "contract.hpp"

#include <algorithm>
#include <format>
#include <ranges>
#include <spdlog/spdlog.h>
#include <tracy/Tracy.hpp>
#include <utility>

namespace poker {

template <types::EngineTraits TraitsType>
void PokerEngine<TraitsType>::ReserveBuffers() {
  const std::size_t playerCount = players_.size();
  potContributionTiers_.reserve(playerCount);
  eligiblePlayers_.reserve(playerCount);
  evaluatedHands_.reserve(playerCount);
  showdownSnapshots_.reserve(playerCount);
  state_.prevActions.reserve(playerCount * 4);
}

template <types::EngineTraits TraitsType>
void PokerEngine<TraitsType>::NextStage() {
  for (const auto &player : players_) {
    ASSERT(player != nullptr, "player must not be null");
    const common::TMoney playerAmount = player->GetCurrentBet();
    state_.pot += playerAmount;
    player->TakeMoney(playerAmount);
    player->AddToPotContribution(playerAmount);
    player->SetCurrentBet(0);
  }
  state_.AdvanceStage();
}

template <types::EngineTraits TraitsType>
std::expected<void, errors::AppError> PokerEngine<TraitsType>::Start() {
  ZoneScoped;
  constexpr int flopCardCount = 3;
  constexpr int turnCardCount = 1;
  constexpr int riverCardCount = 1;

  ReserveBuffers();

  try {
    while (true) {
      ZoneScopedN("PokerGame::Hand");
      state_.Reset();

      const auto result = PostBlinds()
                              .and_then([this] { return DealHoleCards(); })
                              .and_then([this] { return DoBettingRound(); })
                              .and_then([this] { return DealCommunityCards(flopCardCount); })
                              .and_then([this] { return DoBettingRound(); })
                              .and_then([this] { return DealCommunityCards(turnCardCount); })
                              .and_then([this] { return DoBettingRound(); })
                              .and_then([this] { return DealCommunityCards(riverCardCount); })
                              .and_then([this] { return DoBettingRound(); })
                              .and_then([this] { return ShowDown(); })
                              .transform([this] { ClearAndReset(); });

      if (!result) {
        return std::unexpected(result.error());
      }
    }
  } catch (const contract::exception &error) {
    SPDLOG_CRITICAL("contract_violation error=[{}]", error.what());
  }
  return {};
}

template <types::EngineTraits TraitsType>
std::expected<void, errors::AppError> PokerEngine<TraitsType>::PostBlinds() {
  ZoneScoped;
  PRECOND(state_.stage == common::Stage::PreDeal, std::format("stage={}", static_cast<int>(state_.stage)));
  PRECOND(players_.size() >= 2, std::format("players_size={}", players_.size()));

  const types::PlayerIdx smallBlindIndex = PlayerSmallBlind();
  const types::PlayerIdx bigBlindIndex = PlayerBigBlind();
  ASSERT(players_.at(smallBlindIndex) != nullptr, std::format("player_idx={}", smallBlindIndex));
  ASSERT(players_.at(bigBlindIndex) != nullptr, std::format("player_idx={}", bigBlindIndex));

  PlayerBase &smallBlindPlayer = *players_.at(smallBlindIndex);
  PlayerBase &bigBlindPlayer = *players_.at(bigBlindIndex);

  const auto smallBlindAmount = static_cast<common::TMoney>(config_.smallBlind);
  const auto bigBlindAmount = static_cast<common::TMoney>(config_.bigBlind);

  if (!smallBlindPlayer.SetCurrentBet(smallBlindAmount)) {
    return std::unexpected(errors::AppError(errors::ClientError::NotEnoughMoney,
                                            std::format("small blind player does not have enough money. player_id=[{}] money=[{}] sb=[{}]",
                                                        smallBlindPlayer.GetPlayerId(), smallBlindPlayer.GetMoney(), smallBlindAmount)));
  }

  if (!bigBlindPlayer.SetCurrentBet(bigBlindAmount)) {
    return std::unexpected(errors::AppError(errors::ClientError::NotEnoughMoney,
                                            std::format("big blind player does not have enough money. player_id=[{}] money=[{}] bb=[{}]",
                                                        bigBlindPlayer.GetPlayerId(), bigBlindPlayer.GetMoney(), bigBlindAmount)));
  }

  state_.lastRaiseTo = bigBlindAmount;

  SPDLOG_DEBUG("blinds_posted sb_player={} sb={} bb_player={} bb={}", smallBlindPlayer.GetPlayerId(), smallBlindAmount,
               bigBlindPlayer.GetPlayerId(), bigBlindAmount);

  return {};
}

template <types::EngineTraits TraitsType>
std::expected<void, errors::AppError> PokerEngine<TraitsType>::DealHoleCards() {
  ZoneScoped;
  PRECOND(state_.stage == common::Stage::PreDeal, state_.stage);
  PRECOND(deck_.GetNumCardsLeft() == constants::deckSize, std::format("cards_left={}", deck_.GetNumCardsLeft()));
  PRECOND(!players_.empty(), std::format("players_size={}", players_.size()));

  const types::PlayerIdx startFrom = PlayerUnderTheGun();
  const auto dealToPlayer = [this](PlayerBase &player) -> std::expected<void, errors::AppError> {
    const auto cards = deck_.DealTwoCards();
    if (!cards.has_value()) {
      return std::unexpected(cards.error());
    }
    player.DealCards(cards.value());
    return {};
  };

  if (const auto result = ForEachPlayer(players_, dealToPlayer, startFrom); !result.has_value()) {
    return std::unexpected(result.error());
  }

  state_.stage = common::Stage::PreFlop;
  POSTCOND(state_.stage == common::Stage::PreFlop, state_.stage);
  return {};
}

template <types::EngineTraits TraitsType>
std::expected<void, errors::AppError> PokerEngine<TraitsType>::DoBettingRound() {
  ZoneScoped;
  constexpr auto isBettingStage = [](const common::Stage stage) {
    return stage == common::Stage::PreFlop || stage == common::Stage::Flop || stage == common::Stage::Turn || stage == common::Stage::River;
  };
  PRECOND(isBettingStage(state_.stage), state_.stage);

  const types::PlayerIdx startIndex = state_.stage == common::Stage::PreFlop ? PlayerUnderTheGun() : PlayerSmallBlind();

  const auto promptAndAct = [this](PlayerBase &player) -> std::expected<void, errors::AppError> {
    return player.PromptNextAction(state_)
        .and_then([this, &player](const common::Action action) { return IsValidAction(player, action, state_, config_); })
        .transform([this, &player](const common::Action action) { DoAction(player, action); });
  };

  if (const auto result = ForEachPlayer(players_, promptAndAct, startIndex, true); !result) {
    return std::unexpected(result.error());
  }

  return {};
}

template <types::EngineTraits TraitsType>
std::expected<common::Action, errors::AppError> PokerEngine<TraitsType>::IsValidAction(const PlayerBase &player, const common::Action &action,
                                                                                       const common::RoundState &state,
                                                                                       const config::GameConfig &config) {
  ZoneScoped;
  switch (action.command) {
  case common::Command::Fold:
    return action;
  case common::Command::CheckCall:
    if (!player.HasMoney(state.lastRaiseTo)) {
      return std::unexpected(
          errors::AppError(errors::ClientError::NotEnoughMoney,
                           std::format("player does not have enough money to call. player_id=[{}] money=[{}] required_amount=[{}]",
                                       player.GetPlayerId(), player.GetMoney(), state.lastRaiseTo)));
    }
    break;
  case common::Command::Raise:
    if (!player.HasMoney(action.amount)) {
      return std::unexpected(
          errors::AppError(errors::ClientError::NotEnoughMoney,
                           std::format("player does not have enough money to raise. player_id=[{}] money=[{}] amount=[{}]",
                                       player.GetPlayerId(), player.GetMoney(), action.amount)));
    }
    if (action.amount < config.bigBlind) {
      return std::unexpected(
          errors::AppError(errors::ClientError::RaiseLessThanBB,
                           std::format("raise amount is below big blind. player_id=[{}] money=[{}] amount=[{}] bb=[{}]",
                                       player.GetPlayerId(), player.GetMoney(), action.amount, config.bigBlind)));
    }
    if (action.amount < 2 * state.lastRaiseTo) {
      return std::unexpected(
          errors::AppError(errors::ClientError::RaiseLessThanPrevRaise,
                           std::format("raise amount is below minimum raise. player_id=[{}] money=[{}] amount=[{}] min_raise=[{}]",
                                       player.GetPlayerId(), player.GetMoney(), action.amount, 2 * state.lastRaiseTo)));
    }
    break;
  }

  return action;
}

template <types::EngineTraits TraitsType>
void PokerEngine<TraitsType>::DoAction(PlayerBase &player, const common::Action &action) {
  ZoneScoped;
  switch (action.command) {
  case common::Command::Fold:
    player.FoldRound();
    SPDLOG_DEBUG("player_action player_id={} command=fold money={}", player.GetPlayerId(), player.GetMoney());
    break;
  case common::Command::CheckCall: {
    const bool hasEnoughMoney = player.SetCurrentBet(state_.lastRaiseTo);
    ASSERT(hasEnoughMoney,
           std::format("player_id=[{}] money=[{}] required_amount=[{}]", player.GetPlayerId(), player.GetMoney(), state_.lastRaiseTo));
    SPDLOG_DEBUG("player_action player_id={} command=check_call current_bet={} money={}", player.GetPlayerId(), player.GetCurrentBet(),
                 player.GetMoney());
    break;
  }
  case common::Command::Raise: {
    state_.lastRaiseTo = action.amount;
    const bool hasEnoughMoney = player.SetCurrentBet(state_.lastRaiseTo);
    ASSERT(hasEnoughMoney, std::format("player_id=[{}] money=[{}] raise_to=[{}]", player.GetPlayerId(), player.GetMoney(), state_.lastRaiseTo));
    SPDLOG_DEBUG("player_action player_id={} command=raise raise_to={} money={}", player.GetPlayerId(), state_.lastRaiseTo, player.GetMoney());
    break;
  }
  }
  state_.prevActions.emplace_back(action);
}

template <types::EngineTraits TraitsType>
std::expected<void, errors::AppError> PokerEngine<TraitsType>::DealCommunityCards(const int numOfCards) {
  ZoneScoped;
  constexpr auto canDealCommunityCards = [](const common::Stage stage) {
    return stage == common::Stage::PreFlop || stage == common::Stage::Flop || stage == common::Stage::Turn;
  };
  PRECOND(canDealCommunityCards(state_.stage), std::format("stage={}", static_cast<int>(state_.stage)));
  PRECOND(state_.communityCardCount + numOfCards <= constants::communityCardCount,
          std::format("community_cards={} num_of_cards={}", state_.communityCardCount, numOfCards));

  for ([[maybe_unused]] const int dealIndex : std::views::iota(0, numOfCards)) {
    const auto result = deck_.DrawRandomCard();
    if (!result) {
      return std::unexpected(result.error());
    }
    state_.AddCommunityCard(result.value());
  }

  NextStage();
  return {};
}

template <types::EngineTraits TraitsType>
std::expected<void, errors::AppError> PokerEngine<TraitsType>::ShowDown() {
  ZoneScoped;
  const auto extractContribution = [](const std::unique_ptr<PlayerBase> &player) { return player->GetTotalPotContribution(); };
  const auto extractSnapshot = [](const std::unique_ptr<PlayerBase> &player) { return player->GetSnapshot(); };
  const auto evaluatePlayer = [this](const PlayerBase *player) { return EvaluatePlayerHand(player); };

  potContributionTiers_.clear();
  std::ranges::transform(players_, std::back_inserter(potContributionTiers_), extractContribution);
  std::ranges::sort(potContributionTiers_);
  const auto [uniqueEnd, eraseEnd] = std::ranges::unique(potContributionTiers_);
  potContributionTiers_.erase(uniqueEnd, eraseEnd);

  common::TMoney previousTier{0};
  for (const common::TMoney tier : potContributionTiers_) {
    if (tier == 0) {
      continue;
    }

    eligiblePlayers_.clear();
    common::TMoney tierPotAmount{0};
    const common::TMoney tierContribution = tier - previousTier;

    for (const auto &player : players_) {
      if (player->GetTotalPotContribution() < tier) {
        continue;
      }
      tierPotAmount += tierContribution;
      if (!player->Folded()) {
        eligiblePlayers_.emplace_back(player.get());
      }
    }

    if (eligiblePlayers_.empty()) {
      return std::unexpected(errors::AppError(errors::SimError::NoEligiblePlayersInShowdownTier,
                                              std::format("no eligible players in showdown tier. tier=[{}] tier_pot=[{}]", tier, tierPotAmount)));
    }

    if (eligiblePlayers_.size() == 1) {
      eligiblePlayers_.front()->AddRoundWinnings(tierPotAmount);
    } else {
      ZoneScopedN("PokerGame::ShowDown::EvaluateTier");
      evaluatedHands_.clear();
      std::ranges::transform(eligiblePlayers_, std::back_inserter(evaluatedHands_), evaluatePlayer);
      const std::uint32_t winningScore = std::ranges::max(evaluatedHands_);
      const auto winnerCount = std::ranges::count(evaluatedHands_, winningScore);
      const common::TMoney winAmount = tierPotAmount / static_cast<common::TMoney>(winnerCount);

      const auto isWinner = [winningScore](const auto &scoreAndPlayer) { return std::get<0>(scoreAndPlayer) == winningScore; };
      for (const auto [handScore, player] : std::views::zip(evaluatedHands_, eligiblePlayers_) | std::views::filter(isWinner)) {
        player->AddRoundWinnings(winAmount);
      }
    }
    previousTier = tier;
  }

  showdownSnapshots_.clear();
  std::ranges::transform(players_, std::back_inserter(showdownSnapshots_), extractSnapshot);
  const events::ShowdownResult showdownResult{.playersSnapshot = showdownSnapshots_, .stateSnapshot = &state_};
  const auto notifyShowdownResult = [&showdownResult](PlayerBase &player) { return player.NotifyEvent(showdownResult); };
  return ForEachPlayer(players_, notifyShowdownResult);
}

template <types::EngineTraits TraitsType>
void PokerEngine<TraitsType>::ClearAndReset() {
  ZoneScoped;
  state_.Reset();
  deck_.Reset();

  for (const auto &player : players_) {
    ASSERT(player != nullptr, "player must not be null");
    player->AddMoney(player->GetRoundWinnings());
    player->ResetRoundState();
  }
}

template <types::EngineTraits TraitsType>
types::PlayerIdx PokerEngine<TraitsType>::PlayerSmallBlind() const {
  PRECOND(!players_.empty(), std::format("players_size={}", players_.size()));
  PRECOND(dealerIndex_ < players_.size(), std::format("dealer_idx={} players_size={}", dealerIndex_, players_.size()));

  return (dealerIndex_ + 1) % players_.size();
}

template <types::EngineTraits TraitsType>
types::PlayerIdx PokerEngine<TraitsType>::PlayerBigBlind() const {
  PRECOND(!players_.empty(), std::format("players_size={}", players_.size()));
  PRECOND(dealerIndex_ < players_.size(), std::format("dealer_idx={} players_size={}", dealerIndex_, players_.size()));

  return (dealerIndex_ + 2) % players_.size();
}

template <types::EngineTraits TraitsType>
types::PlayerIdx PokerEngine<TraitsType>::PlayerUnderTheGun() const {
  PRECOND(!players_.empty(), std::format("players_size={}", players_.size()));
  PRECOND(dealerIndex_ < players_.size(), std::format("dealer_idx={} players_size={}", dealerIndex_, players_.size()));

  return (dealerIndex_ + 3) % players_.size();
}

template <types::EngineTraits TraitsType>
std::uint32_t PokerEngine<TraitsType>::EvaluatePlayerHand(const PlayerBase *player) const {
  ZoneScoped;
  PRECOND(player != nullptr, "player must not be null");
  PRECOND(player->GetCard<0>().has_value(), "player must have cards for their hand to be evaluated");
  PRECOND(player->GetCard<1>().has_value(), "player must have cards for their hand to be evaluated");
  return static_cast<std::uint32_t>(Evaluator::Evaluate(std::make_pair(*player->GetCard<0>(), *player->GetCard<1>()), state_.CommunityCards()));
}

}
