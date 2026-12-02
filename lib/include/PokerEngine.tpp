#ifndef POKER_ENGINE_TPP
#define POKER_ENGINE_TPP

#include "PokerEngine.hpp"
#include "contract.hpp"

#include <algorithm>
#include <format>
#include <iostream>
#include <ranges>
#include <set>
#include <spdlog/spdlog.h>
#include <tracy/Tracy.hpp>
#include <utility>

namespace poker {

template <typename EngineTraits>
std::expected<void, errors::AppError> PokerEngine<EngineTraits>::Start() {
  ZoneScoped;
  try {
    while (true) {
      ZoneScopedN("PokerGame::Hand");
      state_ = {.stage = common::Stage::PreDeal, .pot = 0, .prevActions = {}, .lastRaiseTo = 0};

      // clang-format off
      auto result = 
              PostBlinds()
              .and_then([this]() { return DealHoleCards(); })
              .and_then([this]() { return DoBettingRound(); })
              .and_then([this]() { return DealCommunityCards(3); }) // flop
              .and_then([this]() { return DoBettingRound(); })
              .and_then([this]() { return DealCommunityCards(1); }) // turn
              .and_then([this]() { return DoBettingRound(); })
              .and_then([this]() { return DealCommunityCards(1); }) // river
              .and_then([this]() { return DoBettingRound(); })
              .and_then([this]() { return ShowDown(); })
              .and_then([this]() { return ClearAndReset(); });
      // clang-format on

      if (!result) {
        return std::unexpected(result.error());
      }
    }
  } catch (contract::exception &e) {
    std::cerr << std::endl << e.what() << std::endl;
  }
  return {};
}

template <typename EngineTraits>
std::expected<void, errors::AppError> PokerEngine<EngineTraits>::PostBlinds() {
  ZoneScoped;
  PRECOND(state_.stage == common::Stage::PreDeal, std::format("stage={}", static_cast<int>(state_.stage)));
  PRECOND(players_.size() >= 2, std::format("players_size={}", players_.size()));

  const types::PlayerIdx sbIdx = PlayerSmallBlind();
  const types::PlayerIdx bbIdx = PlayerBigBlind();
  ASSERT(players_.at(sbIdx) != nullptr, std::format("player_idx={}", sbIdx));
  ASSERT(players_.at(bbIdx) != nullptr, std::format("player_idx={}", bbIdx));

  PlayerBase &sbPlayer = *players_.at(sbIdx);
  PlayerBase &bbPlayer = *players_.at(bbIdx);

  const auto sbAmount = static_cast<common::TMoney>(config_.sb);
  const auto bbAmount = static_cast<common::TMoney>(config_.bb);

  if (!sbPlayer.SetCurrentBet(sbAmount)) {
    return std::unexpected(errors::AppError(errors::ClientError::NotEnoughMoney,
                                            std::format("small blind player does not have enough money. player_id=[{}] money=[{}] sb=[{}]",
                                                        sbPlayer.GetPlayerId(), sbPlayer.GetMoney(), sbAmount)));
  }

  if (!bbPlayer.SetCurrentBet(bbAmount)) {
    return std::unexpected(errors::AppError(errors::ClientError::NotEnoughMoney,
                                            std::format("big blind player does not have enough money. player_id=[{}] money=[{}] bb=[{}]",
                                                        bbPlayer.GetPlayerId(), bbPlayer.GetMoney(), bbAmount)));
  }

  state_.lastRaiseTo = bbAmount;

  SPDLOG_DEBUG("blinds_posted sb_player=[{}] sb=[{}] bb_player=[{}] bb=[{}]", sbPlayer.GetPlayerId(), sbAmount, bbPlayer.GetPlayerId(), bbAmount);

  return {};
}

template <typename EngineTraits>
std::expected<void, errors::AppError> PokerEngine<EngineTraits>::DealHoleCards() {
  ZoneScoped;
  PRECOND(state_.stage == common::Stage::PreDeal, state_.stage);
  PRECOND(deck_.GetNumCardsLeft() == DECK_SIZE, std::format("cards_left={}", deck_.GetNumCardsLeft()));
  PRECOND(players_.size() > 0, std::format("players_size={}", players_.size()));

  types::PlayerIdx startFrom = PlayerUnderTheGun();
  auto result = ForEachPlayer(
      players_,
      [this](PlayerBase &player) -> std::expected<void, errors::AppError> {
        auto cards = deck_.DealTwoCards();
        if (!cards.has_value()) {
          return std::unexpected(cards.error());
        }
        player.dealCards(cards.value());
        return {};
      },
      startFrom);

  if (!result.has_value()) {
    return std::unexpected(result.error());
  }

  state_.stage = common::Stage::PreFlop;
  POSTCOND(state_.stage == common::Stage::PreFlop, state_.stage);
  return {};
}

/**
 * Performs a single betting round by
 *  1. checking the stage in 'state' is [PreFlop|Flop|Turn|River]
 *  2. begin at the under the gun or SB
 *  3. for each players, prompts for the next action, then validates, then
 * performs action
 */
template <typename EngineTraits>
std::expected<void, errors::AppError> PokerEngine<EngineTraits>::DoBettingRound() {
  ZoneScoped;
  PRECOND(state_.stage == common::Stage::PreFlop || state_.stage == common::Stage::Flop || state_.stage == common::Stage::Turn ||
              state_.stage == common::Stage::River,
          state_.stage);

  types::PlayerIdx startIdx = state_.stage == common::Stage::PreFlop ? PlayerUnderTheGun() : PlayerSmallBlind();

  auto promptAndAct = [this](PlayerBase &player) -> std::expected<void, errors::AppError> {
    return player.PromptNextAction(state_)
        .and_then([this, &player](common::Action action) { return isValidAction(player, action, state_, config_); })
        .and_then([this, &player](common::Action action) { return DoAction(player, action); });
  };

  auto result = ForEachPlayer(players_, promptAndAct, startIdx, true);
  if (!result) {
    return std::unexpected(result.error());
  }

  return {};
}

template <typename EngineTraits>
std::expected<common::Action, errors::AppError> PokerEngine<EngineTraits>::isValidAction(const PlayerBase &player, const common::Action &action,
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
    if (action.amount < config.bb) {
      return std::unexpected(
          errors::AppError(errors::ClientError::RaiseLessThanBB,
                           std::format("raise amount is below big blind. player_id=[{}] money=[{}] amount=[{}] bb=[{}]",
                                       player.GetPlayerId(), player.GetMoney(), action.amount, config.bb)));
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

template <typename EngineTraits>
std::expected<void, errors::AppError> PokerEngine<EngineTraits>::DoAction(PlayerBase &player, const common::Action &action) {
  ZoneScoped;
  switch (action.command) {
  case common::Command::Fold:
    player.FoldRound();
    SPDLOG_DEBUG("player_action player_id=[{}] command=[fold] money=[{}]", player.GetPlayerId(), player.GetMoney());
    break;
  case common::Command::CheckCall: {
    auto hasEnoughMoney = player.SetCurrentBet(state_.lastRaiseTo);
    ASSERT(hasEnoughMoney,
           std::format("player_id=[{}] money=[{}] required_amount=[{}]", player.GetPlayerId(), player.GetMoney(), state_.lastRaiseTo));
    SPDLOG_DEBUG("player_action player_id=[{}] command=[check_call] current_bet=[{}] money=[{}]", player.GetPlayerId(), player.GetCurrentBet(),
                 player.GetMoney());
    break;
  }
  case common::Command::Raise:
    state_.lastRaiseTo = action.amount;
    auto hasEnoughMoney = player.SetCurrentBet(state_.lastRaiseTo);
    ASSERT(hasEnoughMoney, std::format("player_id=[{}] money=[{}] raise_to=[{}]", player.GetPlayerId(), player.GetMoney(), state_.lastRaiseTo));
    SPDLOG_DEBUG("player_action player_id=[{}] command=[raise] raise_to=[{}] money=[{}]", player.GetPlayerId(), state_.lastRaiseTo,
                 player.GetMoney());
    break;
  }
  state_.prevActions.emplace_back(action);
  return {};
}

template <typename EngineTraits>
std::expected<void, errors::AppError> PokerEngine<EngineTraits>::DealCommunityCards(std::uint8_t numOfCards) {
  ZoneScoped;
  PRECOND(state_.stage == common::Stage::PreFlop || state_.stage == common::Stage::Flop || state_.stage == common::Stage::Turn,
          std::format("stage={}", static_cast<int>(state_.stage)));
  PRECOND(state_.communityCards.size() + numOfCards <= 5,
          std::format("community_cards={} num_of_cards={}", state_.communityCards.size(), numOfCards)); // all the cards we deal should be less than 5

  while (numOfCards-- > 0) {
    auto result = deck_.DrawRandomCard();
    if (!result)
      return std::unexpected(result.error());
    state_.communityCards.emplace_back(result.value());
  }

  NextStage();
  return {};
}

// get each player who hasn't folded, sort them by pot contribution, evaluate
// the hand's "score", then for each L_i pot contribution level determine the
// winner/s of that pot and distribute evenly.
template <typename EngineTraits>
std::expected<void, errors::AppError> PokerEngine<EngineTraits>::ShowDown() {
  ZoneScoped;

  auto potContributionAscending = [](const auto &p1, const auto &p2) { return p1.get().GetCurrentBet() < p2.get().GetCurrentBet(); };

  std::set<common::TMoney> potContibutionTiers = players_ | std::views::transform(&PlayerBase::GetTotalPotContribution) | std::ranges::to<std::set>();

  common::TMoney prevTier{0};
  for (const common::TMoney tier : potContibutionTiers) {
    if (tier == 0)
      continue;

    types::PlayerPtrContainer eligiblePlayers;
    common::TMoney tierPotAmount{0};
    auto tierContribution = tier - prevTier;

    for (const auto &player : players_) {

      if (player->GetTotalPotContribution() < tier) {
        continue;
      }
      tierPotAmount += tierContribution;
      if (!player->Folded()) {
        eligiblePlayers.emplace_back(player.get());
      }
    }

    if (eligiblePlayers.empty())
      return std::unexpected(errors::AppError(errors::SimError::NoEligiblePlayersInShowdownTier,
                                              std::format("no eligible players in showdown tier. tier=[{}] tier pot=[{}]", tier, tierPotAmount)));

    if (eligiblePlayers.size() == 1) {
      eligiblePlayers.at(0)->AddRoundWinnings(tierPotAmount);
    } else {
      ZoneScopedN("PokerGame::ShowDown::EvaluateTier");
      auto evaluatedHands =
          eligiblePlayers | std::views::transform([&](auto *player) { return EvaluatePlayerHand(player); }) | std::ranges::to<std::vector>();
      auto max = std::ranges::max(evaluatedHands);
      auto tierWinners = std::views::zip(evaluatedHands, eligiblePlayers) | std::views::filter([&](auto z) { return std::get<0>(z) == max; }) |
                         std::ranges::to<std::vector>();
      common::TMoney winAmount = tierPotAmount / std::ranges::size(tierWinners);

      for (auto [handScore, player] : tierWinners) {
        player->AddRoundWinnings(winAmount);
      }
    }
    prevTier = tier;
  }

  auto snapshots = players_ | std::views::transform(&PlayerBase::GetSnapshot) | std::ranges::to<std::vector>();
  events::ShowdownResult showdownResult{snapshots, state_};
  auto notifyShowdownResult = [&showdownResult](PlayerBase &player) -> std::expected<void, poker::errors::AppError> {
    std::ignore = player.NotifyEvent(showdownResult);
    return {};
  };

  std::ignore = ForEachPlayer(players_, notifyShowdownResult);

  return {};
}

template <typename EngineTraits>
std::expected<void, errors::AppError> PokerEngine<EngineTraits>::ClearAndReset() {
  ZoneScoped;
  state_.Reset();
  deck_.Reset();

  std::ignore = ForEachPlayer(players_, [&](PlayerBase &player) {
    player.AddMoney(player.GetRoundWinnings());
    player.ResetRoundState();
    return std::expected<void, errors::AppError>();
  });

  return {};
}

template <typename EngineTraits>
types::PlayerIdx PokerEngine<EngineTraits>::PlayerSmallBlind() const {
  PRECOND(players_.size() > 0, std::format("players_size={}", players_.size()));
  PRECOND(dealerIdx_ >= 0 && dealerIdx_ < players_.size(), std::format("dealer_idx={} players_size={}", dealerIdx_, players_.size()));

  return (dealerIdx_ + 1) % players_.size();
}

template <typename EngineTraits>
types::PlayerIdx PokerEngine<EngineTraits>::PlayerBigBlind() const {
  PRECOND(players_.size() > 0, std::format("players_size={}", players_.size()));
  PRECOND(dealerIdx_ >= 0 && dealerIdx_ < players_.size(), std::format("dealer_idx={} players_size={}", dealerIdx_, players_.size()));

  return (dealerIdx_ + 2) % players_.size();
}

template <typename EngineTraits>
types::PlayerIdx PokerEngine<EngineTraits>::PlayerUnderTheGun() const {
  PRECOND(players_.size() > 0, std::format("players_size={}", players_.size()));
  PRECOND(dealerIdx_ >= 0 && dealerIdx_ < players_.size(), std::format("dealer_idx={} players_size={}", dealerIdx_, players_.size()));

  return (dealerIdx_ + 3) % players_.size();
}

template <typename EngineTraits>
std::int32_t PokerEngine<EngineTraits>::EvaluatePlayerHand(const PlayerBase *player) {
  ZoneScoped;
  PRECOND(player->GetCard<0>().has_value(), "player must have cards for their hand to be evaluated");
  PRECOND(player->GetCard<1>().has_value(), "player must have cards for their hand to be evaluated");
  return Evaluator::Evaluate(std::make_pair(*player->GetCard<0>(), *player->GetCard<1>()), state_.communityCards);
}

} // namespace poker

#endif // POKER_ENGINE_TPP
