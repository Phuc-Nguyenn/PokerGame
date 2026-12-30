#include "Common.hpp"
#include "contract.hpp"

#include <format>

namespace poker::common {

std::ostream &operator<<(std::ostream &output, const Command command) {
  switch (command) {
  case Command::Fold:
    output << "Fold";
    break;
  case Command::CheckCall:
    output << "Check/Call";
    break;
  case Command::Raise:
    output << "Raise";
    break;
  default:
    output << "Unknown Command";
    break;
  }
  return output;
}

std::ostream &operator<<(std::ostream &output, const Action action) {
  output << action.command;
  if (action.command == Command::Raise) {
    output << action.amount;
  }
  return output;
}

std::ostream &operator<<(std::ostream &output, const Stage stage) {
  switch (stage) {
  case Stage::Init:
    output << "Init";
    break;
  case Stage::PreDeal:
    output << "PreDeal";
    break;
  case Stage::PreFlop:
    output << "PreFlop";
    break;
  case Stage::Flop:
    output << "Flop";
    break;
  case Stage::Turn:
    output << "Turn";
    break;
  case Stage::River:
    output << "River";
    break;
  case Stage::ShowDown:
    output << "ShowDown";
    break;
  case Stage::StopPlay:
    output << "StopPlay";
    break;
  case Stage::NumberOfStages:
    break;
  }
  return output;
}

void RoundState::AddCommunityCard(const Card card) {
  PRECOND(communityCardCount < constants::communityCardCount,
          std::format("community_card_count={} max={}", communityCardCount, constants::communityCardCount));
  communityCards[communityCardCount++] = card;
}

void RoundState::AdvanceStage() {
  PRECOND(static_cast<int>(stage) < static_cast<int>(Stage::NumberOfStages), std::format("stage={}", static_cast<int>(stage)));
  stage = static_cast<Stage>(static_cast<int>(stage) + 1);
  lastRaiseTo = 0;
}

void RoundState::Reset() {
  stage = Stage::PreDeal;
  pot = 0;
  communityCardCount = 0;
  prevActions.clear();
  lastRaiseTo = 0;
}

}
