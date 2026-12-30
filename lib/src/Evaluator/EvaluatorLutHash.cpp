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

// Bias each 4-bit suit counter to 3 so reaching 5 cards sets the MSB (bit 3, 0x8) without overflow into neighboring suits.
constexpr std::uint64_t N_flush_bias = 0x3333ULL;
constexpr std::uint32_t N_flush_check_mask = 0x8888u;
constexpr std::uint32_t N_flush_rank_mask = 0x1FFFu;

consteval std::array<std::uint64_t, constants::N_deck_size> MakeCardKeys() {
  std::array<std::uint64_t, constants::N_deck_size> cardKeys{};
  for (const Card &card : Card::AllCards()) {
    const int rankIndex = common::RankToIndex(card.rank);
    const int suitIndex = common::SuitToIndex(card.suit);
    // Upper 32 bits store the additive rank key; lower 16 bits store 4-bit suit counters (4 bits per suit).
    cardKeys[card.ToIdx()] =
        (static_cast<std::uint64_t>(generated::kRankWeights[rankIndex]) << 32) | (std::uint64_t{1} << (4 * suitIndex));
  }
  return cardKeys;
}

consteval std::array<std::uint64_t, constants::N_deck_size> MakeCardFlushBits() {
  std::array<std::uint64_t, constants::N_deck_size> flushBits{};
  for (const Card &card : Card::AllCards()) {
    const int rankIndex = common::RankToIndex(card.rank);
    const int suitIndex = common::SuitToIndex(card.suit);
    // Pack four 13-bit suit rank masks into 16-bit lanes of a 64-bit word.
    flushBits[card.ToIdx()] = std::uint64_t{1} << ((16 * suitIndex) + rankIndex);
  }
  return flushBits;
}

constexpr std::array<std::uint64_t, constants::N_deck_size> kCardKeys = MakeCardKeys();
constexpr std::array<std::uint64_t, constants::N_deck_size> kCardFlushBits = MakeCardFlushBits();

inline std::uint32_t EvaluateSeven(const Card firstCard, const Card secondCard, const Card thirdCard, const Card fourthCard,
                                   const Card fifthCard, const Card sixthCard, const Card seventhCard) {
  const std::uint8_t index0 = firstCard.ToIdx();
  const std::uint8_t index1 = secondCard.ToIdx();
  const std::uint8_t index2 = thirdCard.ToIdx();
  const std::uint8_t index3 = fourthCard.ToIdx();
  const std::uint8_t index4 = fifthCard.ToIdx();
  const std::uint8_t index5 = sixthCard.ToIdx();
  const std::uint8_t index6 = seventhCard.ToIdx();

  const std::uint64_t handKey = ((N_flush_bias + kCardKeys[index0]) + (kCardKeys[index1] + kCardKeys[index2])) +
                                ((kCardKeys[index3] + kCardKeys[index4]) + (kCardKeys[index5] + kCardKeys[index6]));

  const std::uint32_t flushCheck = static_cast<std::uint32_t>(handKey) & N_flush_check_mask;
  if (flushCheck != 0u) [[unlikely]] {
    const std::uint64_t suitMasks = (kCardFlushBits[index0] | kCardFlushBits[index1]) | (kCardFlushBits[index2] | kCardFlushBits[index3]) |
                                    (kCardFlushBits[index4] | kCardFlushBits[index5]) | kCardFlushBits[index6];
    // Bit index of the set flush MSB is (4 * suitIndex + 3); masking off bits 0..1 and shifting left by 2 yields (16 * suitIndex).
    const int suitShift = (std::countr_zero(flushCheck) & ~3) << 2;
    const std::uint32_t flushMask = static_cast<std::uint32_t>(suitMasks >> suitShift) & N_flush_rank_mask;
    return generated::kFlushLut[flushMask];
  }

  const std::uint32_t rankKey = static_cast<std::uint32_t>(handKey >> 32);
  const std::uint32_t lutIndex = (rankKey & generated::N_row_mask) + generated::kOffsets[rankKey >> generated::N_row_shift];
  return generated::kNoFlushLut[lutIndex];
}

} // namespace

std::uint32_t EvaluatorLutHash::Evaluate(std::span<const Card> cards) {
  ZoneScoped;
  PRECOND(cards.size() == constants::N_hand_card_count,
          std::format("cards_size=[{}] expected=[{}]", cards.size(), constants::N_hand_card_count));
  const std::uint32_t score = EvaluateSeven(cards[0], cards[1], cards[2], cards[3], cards[4], cards[5], cards[6]);
  POSTCOND((score >> 12) >= 1u && (score >> 12) <= 9u, score);
  return score;
}

std::uint32_t EvaluatorLutHash::Evaluate(const std::pair<Card, Card> &holeCards, std::span<const Card> communityCards) {
  ZoneScoped;
  PRECOND(communityCards.size() == constants::N_hand_card_count - 2,
          std::format("community_cards_size=[{}] expected=[{}]", communityCards.size(), constants::N_hand_card_count - 2));
  const std::uint32_t score =
      EvaluateSeven(holeCards.first, holeCards.second, communityCards[0], communityCards[1], communityCards[2], communityCards[3], communityCards[4]);
  POSTCOND((score >> 12) >= 1u && (score >> 12) <= 9u, score);
  return score;
}

} // namespace poker::evaluator::lut_hash
