#pragma once

#include "Card.hpp"

#include <cstdint>
#include <span>
#include <utility>

namespace poker::evaluator::lut_hash {

class EvaluatorLutHash {
public:
  EvaluatorLutHash() = default;

  static std::uint32_t Evaluate(std::span<const Card> cards);
  static std::uint32_t Evaluate(const std::pair<Card, Card> &holeCards, std::span<const Card> communityCards);
};

} // namespace poker::evaluator::lut_hash
