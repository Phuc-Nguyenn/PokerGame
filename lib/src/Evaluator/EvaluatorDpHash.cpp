#include "Evaluator/EvaluatorDpHash.hpp"
#include "Evaluator/Common.hpp"
#include "contract.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <format>
#include <ranges>
#include <tracy/Tracy.hpp>
#include <tuple>

namespace poker::evaluator::dp_hash {

std::uint32_t Eval5NoFlush(std::span<const std::uint8_t, 5> ranks);
std::uint32_t BestOf7NoFlush(std::span<const std::uint8_t, constants::handCardCount> ranks);

std::array<std::uint32_t, noFlushTableSize> BuildNoFlushTable() {
  ZoneScoped;
  constexpr auto isValidPosition = [](const int position) { return position >= 0 && position <= constants::rankCount; };
  constexpr auto isValidCardsLeft = [](const int remaining) { return remaining >= 0 && remaining <= constants::handCardCount; };
  constexpr auto isValidHash = [](const int hashValue) { return hashValue >= 0 && hashValue < noFlushTableSize; };

  std::array<std::uint32_t, noFlushTableSize> noFlushTable{};
  std::array<std::uint8_t, constants::rankCount> rankCounts{};

  const auto generate = [&](this const auto &self, const int rankPosition, const int cardsLeft) -> void {
    PRECOND(isValidPosition(rankPosition), std::format("pos=[{}] max_pos=[{}]", rankPosition, constants::rankCount));
    PRECOND(isValidCardsLeft(cardsLeft), std::format("left=[{}] max_left=[{}]", cardsLeft, constants::handCardCount));

    if (rankPosition == constants::rankCount) {
      if (cardsLeft != 0) {
        return;
      }

      std::array<std::uint8_t, constants::handCardCount> ranks{};
      auto writeIterator = ranks.begin();
      for (const auto [rankIndex, count] : std::views::enumerate(rankCounts)) {
        writeIterator = std::fill_n(writeIterator, count, static_cast<std::uint8_t>(rankIndex));
      }

      const int writtenCount = static_cast<int>(std::distance(ranks.begin(), writeIterator));
      ASSERT(writtenCount == constants::handCardCount, std::format("n=[{}] expected=[{}]", writtenCount, constants::handCardCount));

      const int hash = HashNQuinaryK(rankCounts, constants::handCardCount);
      ASSERT(isValidHash(hash), std::format("hash=[{}] table_size=[{}]", hash, noFlushTableSize));
      noFlushTable[static_cast<std::size_t>(hash)] = BestOf7NoFlush(ranks);
      return;
    }

    const int maxCount = std::min(constants::suitCount, cardsLeft);
    for (const int count : std::views::iota(0, maxCount + 1)) {
      rankCounts[static_cast<std::size_t>(rankPosition)] = static_cast<std::uint8_t>(count);
      self(rankPosition + 1, cardsLeft - count);
    }
    rankCounts[static_cast<std::size_t>(rankPosition)] = 0;
  };

  generate(0, constants::handCardCount);
  return noFlushTable;
}

std::array<std::uint32_t, flushTableSize> BuildFlushTable() {
  ZoneScoped;
  constexpr auto hasFiveOrMoreCards = [](const std::uint32_t mask) { return std::popcount(mask) >= 5; };
  // Shifts the 5-bit window [top..top-4] to bits 4..0 and checks all 5 bits (0b11111).
  constexpr auto hasStraightEndingAt = [](const std::uint32_t mask, const int top) { return ((mask >> (top - 4)) & 31u) == 31u; };
  // Checks Ace (bit 12) and 5-4-3-2 (bits 3..0): 0x100F.
  constexpr auto hasWheelStraight = [](const std::uint32_t mask) { return (mask & 0x100Fu) == 0x100Fu; };
  constexpr auto hasRankBit = [](const std::uint32_t mask, const int rankIndex) { return (mask & (1u << rankIndex)) != 0u; };

  std::array<std::uint32_t, flushTableSize> flushTable{};
  for (const std::uint32_t mask : std::views::iota(0u, static_cast<std::uint32_t>(flushTableSize))) {
    if (!hasFiveOrMoreCards(mask)) {
      continue;
    }

    const auto straightCandidates = std::views::iota(4, constants::rankCount) | std::views::reverse;
    const auto straightTopIterator =
        std::ranges::find_if(straightCandidates, [mask, hasStraightEndingAt](const int top) { return hasStraightEndingAt(mask, top); });
    int straightFlushTop = straightTopIterator != straightCandidates.end() ? *straightTopIterator : -1;
    if (straightFlushTop < 0 && hasWheelStraight(mask)) {
      straightFlushTop = 3;
    }

    if (straightFlushTop >= 0) {
      flushTable[mask] =
          (static_cast<std::uint32_t>(common::HandCategory::StraightFlush) << 20) | (static_cast<std::uint32_t>(straightFlushTop) << 16);
      continue;
    }

    std::uint32_t score = static_cast<std::uint32_t>(common::HandCategory::Flush) << 20;
    int shift = 16;
    int taken = 0;
    const auto descendingRanks = std::views::iota(0, constants::rankCount) | std::views::reverse;
    const auto isPresentRank = [mask, hasRankBit](const int rankIndex) { return hasRankBit(mask, rankIndex); };
    for (const int rankIndex : descendingRanks | std::views::filter(isPresentRank) | std::views::take(5)) {
      score |= static_cast<std::uint32_t>(rankIndex) << shift;
      shift -= 4;
      ++taken;
    }
    ASSERT(taken == 5, std::format("taken=[{}] mask=[{}]", taken, mask));
    flushTable[mask] = score;
  }
  return flushTable;
}

std::uint32_t Eval5NoFlush(const std::span<const std::uint8_t, 5> ranks) {
  ZoneScoped;
  constexpr auto isFullHouse = [](const std::array<std::uint8_t, constants::rankCount> &counts, const std::array<std::uint8_t, 5> &ordered) {
    return counts[ordered[0]] == 3 && counts[ordered[1]] == 2;
  };
  constexpr auto isTwoPair = [](const std::array<std::uint8_t, constants::rankCount> &counts, const std::array<std::uint8_t, 5> &ordered) {
    return counts[ordered[0]] == 2 && counts[ordered[1]] == 2;
  };
  constexpr auto isWheelStraight = [](const int distinctCount, const std::array<std::uint8_t, 5> &ordered) {
    return distinctCount == 5 && ordered[0] == 12 && ordered[1] == 3;
  };
  constexpr auto isStraight = [](const int distinctCount, const std::array<std::uint8_t, 5> &ordered, const bool wheel) {
    return distinctCount == 5 && (ordered[0] - ordered[4] == 4 || wheel);
  };
  constexpr auto isValidRank = [](const std::uint8_t rankIndex) { return rankIndex < constants::rankCount; };
  constexpr auto isValidDistinctCount = [](const int count) { return count >= 2 && count <= 5; };

  std::array<std::uint8_t, constants::rankCount> rankCounts{};
  for (const std::uint8_t rankIndex : ranks) {
    PRECOND(isValidRank(rankIndex), rankIndex);
    ++rankCounts[rankIndex];
    PRECOND(rankCounts[rankIndex] <= constants::suitCount, rankCounts[rankIndex]);
  }

  std::array<std::uint8_t, 5> orderedRanks{};
  int distinctCount = 0;
  for (const int targetCount : std::views::iota(1, constants::suitCount + 1) | std::views::reverse) {
    for (const int rankIndex : std::views::iota(0, constants::rankCount) | std::views::reverse) {
      if (rankCounts[static_cast<std::size_t>(rankIndex)] == targetCount) {
        orderedRanks[static_cast<std::size_t>(distinctCount++)] = static_cast<std::uint8_t>(rankIndex);
      }
    }
  }

  ASSERT(isValidDistinctCount(distinctCount), "at least 2 distinct ranks when there are 5 cards");

  common::HandCategory category{};
  if (rankCounts[orderedRanks[0]] == 4) {
    category = common::HandCategory::Quads;
  } else if (isFullHouse(rankCounts, orderedRanks)) {
    category = common::HandCategory::FullHouse;
  } else if (rankCounts[orderedRanks[0]] == 3) {
    category = common::HandCategory::Trips;
  } else if (isTwoPair(rankCounts, orderedRanks)) {
    category = common::HandCategory::TwoPair;
  } else if (rankCounts[orderedRanks[0]] == 2) {
    category = common::HandCategory::Pair;
  } else {
    const bool wheel = isWheelStraight(distinctCount, orderedRanks);
    if (isStraight(distinctCount, orderedRanks, wheel)) {
      const std::uint32_t straightScore =
          (static_cast<std::uint32_t>(common::HandCategory::Straight) << 20) | ((wheel ? 3u : static_cast<std::uint32_t>(orderedRanks[0])) << 16);
      POSTCOND(common::GetCategory(straightScore) == common::HandCategory::Straight, straightScore);
      return straightScore;
    }
    category = common::HandCategory::HighCard;
  }

  std::uint32_t score = static_cast<std::uint32_t>(category) << 20;
  for (const int slotIndex : std::views::iota(0, distinctCount)) {
    score |= static_cast<std::uint32_t>(orderedRanks[static_cast<std::size_t>(slotIndex)]) << (16 - 4 * slotIndex);
  }

  POSTCOND(common::GetCategory(score) == category, score);
  return score;
}

std::uint32_t BestOf7NoFlush(const std::span<const std::uint8_t, constants::handCardCount> ranks) {
  ZoneScoped;
  constexpr auto isIncludedCard = [](const int cardIndex, const int skipFirst, const int skipSecond) {
    return cardIndex != skipFirst && cardIndex != skipSecond;
  };

  std::uint32_t best = 0;
  for (const int skipFirst : std::views::iota(0, constants::handCardCount)) {
    for (const int skipSecond : std::views::iota(skipFirst + 1, constants::handCardCount)) {
      std::array<std::uint8_t, 5> fiveCardRanks{};
      int handIndex = 0;
      for (const int cardIndex : std::views::iota(0, constants::handCardCount)) {
        if (isIncludedCard(cardIndex, skipFirst, skipSecond)) {
          fiveCardRanks[static_cast<std::size_t>(handIndex++)] = ranks[static_cast<std::size_t>(cardIndex)];
        }
      }
      ASSERT(handIndex == 5, handIndex);
      best = std::max(best, Eval5NoFlush(fiveCardRanks));
    }
  }
  POSTCOND(common::GetCategory(best) <= common::HandCategory::Quads, best);
  return best;
}

EvaluatorDpHash::Tables::Tables() : noFlush(BuildNoFlushTable()), flush(BuildFlushTable()) {}

const EvaluatorDpHash::Tables &EvaluatorDpHash::GetTables() {
  ZoneScoped;
  static const Tables tables;
  return tables;
}

EvaluatorDpHash::EvaluatorDpHash() { std::ignore = GetTables(); }

std::uint32_t EvaluatorDpHash::Evaluate(const std::span<const Card> cards) {
  ZoneScoped;
  constexpr auto hasFlushInSuit = [](const std::uint16_t mask) { return std::popcount(mask) >= 5; };
  constexpr auto isFlushCategory = [](const common::HandCategory category) {
    return category == common::HandCategory::Flush || category == common::HandCategory::StraightFlush;
  };
  constexpr auto isValidHash = [](const int hashValue) { return hashValue >= 0 && hashValue < noFlushTableSize; };

  PRECOND(cards.size() == constants::handCardCount, std::format("cards_size=[{}] expected=[{}]", cards.size(), constants::handCardCount));

  const auto &tables = GetTables();
  std::array<std::uint8_t, constants::rankCount> rankCounts{};
  std::array<std::uint16_t, constants::suitCount> suitMask{};

  for (const Card &card : cards) {
    const int rankIndex = common::RankToIndex(card.rank);
    const int suitIndex = common::SuitToIndex(card.suit);
    PRECOND((suitMask[static_cast<std::size_t>(suitIndex)] & (1u << rankIndex)) == 0,
            std::format("rank=[{}] suit=[{}]", static_cast<int>(card.rank), static_cast<int>(card.suit)));

    ++rankCounts[static_cast<std::size_t>(rankIndex)];
    ASSERT(rankCounts[static_cast<std::size_t>(rankIndex)] <= constants::suitCount,
           std::format("rank_idx=[{}] count=[{}]", rankIndex, rankCounts[static_cast<std::size_t>(rankIndex)]));
    suitMask[static_cast<std::size_t>(suitIndex)] |= static_cast<std::uint16_t>(1u << rankIndex);
  }

  if (const auto flushSuitIterator = std::ranges::find_if(suitMask, hasFlushInSuit); flushSuitIterator != suitMask.end()) {
    const std::uint16_t matchedMask = *flushSuitIterator;
    ASSERT(matchedMask < flushTableSize, std::format("suit_mask=[{}] table_size=[{}]", matchedMask, flushTableSize));
    const std::uint32_t score = tables.flush[matchedMask];
    POSTCOND(isFlushCategory(common::GetCategory(score)),
             std::format("score=[{}] category=[{}]", score, static_cast<int>(common::GetCategory(score))));
    return score;
  }

  const int hash = HashNQuinaryK(rankCounts, constants::handCardCount);
  ASSERT(isValidHash(hash), std::format("hash=[{}] table_size=[{}]", hash, noFlushTableSize));
  const std::uint32_t score = tables.noFlush[static_cast<std::size_t>(hash)];
  POSTCOND(common::GetCategory(score) <= common::HandCategory::Quads,
           std::format("score=[{}] category=[{}]", score, static_cast<int>(common::GetCategory(score))));
  return score;
}

std::uint32_t EvaluatorDpHash::Evaluate(const std::pair<Card, Card> &holeCards, const std::span<const Card> communityCards) {
  ZoneScoped;
  PRECOND(communityCards.size() == constants::communityCardCount,
          std::format("community_cards_size=[{}] expected=[{}]", communityCards.size(), constants::communityCardCount));
  const std::array<Card, constants::handCardCount> hand{
      holeCards.first, holeCards.second, communityCards[0], communityCards[1], communityCards[2], communityCards[3], communityCards[4],
  };
  return Evaluate(hand);
}

}
