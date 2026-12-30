#include "Evaluator/EvaluatorLutHash.hpp"
#include "Constants.hpp"
#include "Evaluator/Common.hpp"
#include "EvaluatorLutHashTables.hpp"
#include "contract.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <format>
#include <tracy/Tracy.hpp>

namespace poker::evaluator::lut_hash {

namespace {

// Bias each 4-bit suit counter to 3 so reaching 5 cards sets bit 3 (0x8) without carry into neighboring suits.
constexpr std::uint64_t flushBias = 0x3333ULL;
constexpr std::uint32_t flushCheckMask = 0x8888u;
constexpr std::uint32_t flushRankMask = 0x1FFFu;

consteval std::array<std::uint64_t, constants::deckSize> MakeCardKeys() {
  std::array<std::uint64_t, constants::deckSize> keys{};
  for (const Card &card : Card::AllCards()) {
    const int rankIndex = common::RankToIndex(card.rank);
    const int suitIndex = common::SuitToIndex(card.suit);
    // Upper 32 bits store additive rank key; lower 16 bits store 4-bit suit counters.
    keys[card.ToIdx()] =
        (static_cast<std::uint64_t>(generated::rankWeights[static_cast<std::size_t>(rankIndex)]) << 32) | (std::uint64_t{1} << (4 * suitIndex));
  }
  return keys;
}

consteval std::array<std::uint64_t, constants::deckSize> MakeCardFlushBits() {
  std::array<std::uint64_t, constants::deckSize> flushBits{};
  for (const Card &card : Card::AllCards()) {
    const int rankIndex = common::RankToIndex(card.rank);
    const int suitIndex = common::SuitToIndex(card.suit);
    // Pack four 13-bit suit rank masks into 16-bit lanes of a 64-bit word.
    flushBits[card.ToIdx()] = std::uint64_t{1} << ((16 * suitIndex) + rankIndex);
  }
  return flushBits;
}

constexpr std::array<std::uint64_t, constants::deckSize> cardKeys = MakeCardKeys();
constexpr std::array<std::uint64_t, constants::deckSize> cardFlushBits = MakeCardFlushBits();

inline std::uint32_t EvaluateSeven(const Card firstCard, const Card secondCard, const Card thirdCard, const Card fourthCard,
                                   const Card fifthCard, const Card sixthCard, const Card seventhCard) {
  const std::uint32_t index0 = firstCard.ToIdx();
  const std::uint32_t index1 = secondCard.ToIdx();
  const std::uint32_t index2 = thirdCard.ToIdx();
  const std::uint32_t index3 = fourthCard.ToIdx();
  const std::uint32_t index4 = fifthCard.ToIdx();
  const std::uint32_t index5 = sixthCard.ToIdx();
  const std::uint32_t index6 = seventhCard.ToIdx();

  const std::uint64_t handKey = ((flushBias + cardKeys[index0]) + (cardKeys[index1] + cardKeys[index2])) +
                                ((cardKeys[index3] + cardKeys[index4]) + (cardKeys[index5] + cardKeys[index6]));

  const std::uint32_t flushCheck = static_cast<std::uint32_t>(handKey) & flushCheckMask;
  if (flushCheck != 0u) [[unlikely]] {
    const std::uint64_t suitMasks = (cardFlushBits[index0] | cardFlushBits[index1]) | (cardFlushBits[index2] | cardFlushBits[index3]) |
                                    (cardFlushBits[index4] | cardFlushBits[index5]) | cardFlushBits[index6];
    // Set flush MSB is at (4 * suitIndex + 3); masking bits 0..1 and shifting left by 2 yields (16 * suitIndex).
    const int suitShift = (std::countr_zero(flushCheck) & ~3) << 2;
    const std::uint32_t flushMask = static_cast<std::uint32_t>(suitMasks >> suitShift) & flushRankMask;
    return generated::flushLut[flushMask];
  }

  const std::uint32_t rankKey = static_cast<std::uint32_t>(handKey >> 32);
  const std::uint32_t lutIndex = (rankKey & generated::rowMask) + generated::offsets[rankKey >> generated::rowShift];
  return generated::noFlushLut[lutIndex];
}

}

std::uint32_t EvaluatorLutHash::Evaluate(const std::span<const Card> cards) {
  ZoneScoped;
  constexpr auto isValidScore = [](const std::uint32_t score) {
    const std::uint32_t category = score >> 12;
    return category >= 1u && category <= 9u;
  };
  PRECOND(cards.size() == constants::handCardCount, std::format("cards_size=[{}] expected=[{}]", cards.size(), constants::handCardCount));
  const std::uint32_t score = EvaluateSeven(cards[0], cards[1], cards[2], cards[3], cards[4], cards[5], cards[6]);
  POSTCOND(isValidScore(score), score);
  return score;
}

std::uint32_t EvaluatorLutHash::Evaluate(const std::pair<Card, Card> &holeCards, const std::span<const Card> communityCards) {
  ZoneScoped;
  constexpr auto isValidScore = [](const std::uint32_t score) {
    const std::uint32_t category = score >> 12;
    return category >= 1u && category <= 9u;
  };
  PRECOND(communityCards.size() == constants::communityCardCount,
          std::format("community_cards_size=[{}] expected=[{}]", communityCards.size(), constants::communityCardCount));
  const std::uint32_t score =
      EvaluateSeven(holeCards.first, holeCards.second, communityCards[0], communityCards[1], communityCards[2], communityCards[3], communityCards[4]);
  POSTCOND(isValidScore(score), score);
  return score;
}

}
