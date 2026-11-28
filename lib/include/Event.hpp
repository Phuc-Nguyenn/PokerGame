#pragma once

#include "Common.hpp"
#include "Types.hpp"
#include "variant"

namespace poker {

// a snapshot of the player's public state other players can view at the end of a round
struct PlayerSnapshot {
  std::string_view id;
  common::TMoney moneyWon;
  common::TMoney totalPotContribution_;
  bool foldedRound;
};

namespace events {
struct ShowdownResult {
  types::PlayerSnapshotContainer playersSnapshot;
  common::RoundState stateSnapshot;
};

using GameEvent = std::variant<ShowdownResult>;
}; // namespace events
}; // namespace poker