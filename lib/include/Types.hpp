#pragma once
 
#include <array>
#include <concepts>
#include <memory>
#include <span>
#include <utility>
#include <vector>
#include "Constants.hpp"
namespace poker {

class PlayerBase;
class PlayerSnapshot;
struct Card;
namespace evaluator::dp_hash {
class EvaluatorDpHash;
}
namespace types {

using PlayerContainer = std::vector<std::unique_ptr<PlayerBase>>;
using PlayerPtrContainer = std::vector<PlayerBase *>;
using ConstPlayerPtrContainer = std::vector<const PlayerBase *>;
using PlayerSnapshotContainer = std::vector<PlayerSnapshot>;
using PlayerIdx = types::PlayerContainer::size_type;
using CardsContainer = std::array<Card, constants::N_deck_size>;

template<typename T>
concept Evaluator = requires(std::span<Card> cards, std::pair<Card, Card> hole)
{
	{ T::Evaluate(cards) } -> std::integral;
	{ T::Evaluate(hole, cards) } -> std::integral;
};

template<typename T>
concept EngineTraits = requires
{
	typename T::Evaluator;
	requires Evaluator<typename T::Evaluator>;
};

struct PokerGameTraits
{
	using Evaluator = poker::evaluator::dp_hash::EvaluatorDpHash;
};

} // namespace types
} // namespace poker