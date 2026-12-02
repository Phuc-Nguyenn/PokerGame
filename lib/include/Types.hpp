#pragma once

#include "Evaluator.hpp"
#include <memory>
#include <vector>

namespace poker {

class PlayerBase;
class PlayerSnapshot;

namespace types {

using PlayerContainer = std::vector<std::unique_ptr<PlayerBase>>;
using PlayerPtrContainer = std::vector<PlayerBase *>;
using ConstPlayerPtrContainer = std::vector<const PlayerBase *>;
using PlayerSnapshotContainer = std::vector<PlayerSnapshot>;
using PlayerIdx = types::PlayerContainer::size_type;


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
	using Evaluator = poker::evaluator::Evaluator;
};

} // namespace types
} // namespace poker