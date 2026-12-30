#pragma once

#include "Constants.hpp"

#include <array>
#include <concepts>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace poker {

class PlayerBase;
struct PlayerSnapshot;
struct Card;
namespace evaluator::dp_hash {
class EvaluatorDpHash;
}
namespace types {

using PlayerContainer = std::vector<std::unique_ptr<PlayerBase>>;
using PlayerPtrContainer = std::vector<PlayerBase *>;
using ConstPlayerPtrContainer = std::vector<const PlayerBase *>;
using PlayerSnapshotContainer = std::vector<PlayerSnapshot>;
using PlayerIdx = PlayerContainer::size_type;
using CardsContainer = std::array<Card, constants::deckSize>;

template <typename EvaluatorType>
concept Evaluator = requires(std::span<const Card> cards, std::pair<Card, Card> holeCards) {
  { EvaluatorType::Evaluate(cards) } -> std::integral;
  { EvaluatorType::Evaluate(holeCards, cards) } -> std::integral;
};

template <typename TraitsType>
concept EngineTraits = requires {
  typename TraitsType::Evaluator;
  requires Evaluator<typename TraitsType::Evaluator>;
};

struct PokerGameTraits {
  using Evaluator = evaluator::dp_hash::EvaluatorDpHash;
};

}
}
