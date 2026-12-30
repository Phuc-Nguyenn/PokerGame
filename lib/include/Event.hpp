#pragma once

#include "Common.hpp"
#include "Types.hpp"

#include <span>
#include <string_view>
#include <variant>

namespace poker {

struct PlayerSnapshot {
  std::string_view id{};
  common::TMoney moneyWon{0};
  common::TMoney totalPotContribution{0};
  bool foldedRound{false};
};

namespace events {

struct ShowdownResult {
  std::span<const PlayerSnapshot> playersSnapshot{};
  const common::RoundState *stateSnapshot{nullptr};
};

using GameEvent = std::variant<ShowdownResult>;

}
}
