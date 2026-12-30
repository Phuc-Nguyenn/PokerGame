#include "Evaluator/EvaluatorDpHash.hpp"
#include "Evaluator/Common.hpp"
#include "contract.hpp"

#include <algorithm>
#include <bit>
#include <tracy/Tracy.hpp>

namespace poker::evaluator::dp_hash {

std::uint32_t Eval5NoFlush(std::span<const int, 5> ranks);
std::uint32_t BestOf7NoFlush(std::span<const int, constants::N_hand_card_count> ranks);

void GenNoFlushTable(int rankPosition, int cardsLeft, std::array<std::uint8_t, constants::N_rank_count> &rankCounts,
                     std::array<std::uint32_t, N_no_flush_table_size> &noFlushTable) {
  PRECOND(rankPosition >= 0 && rankPosition <= constants::N_rank_count, std::format("pos=[{}] max_pos=[{}]", rankPosition, constants::N_rank_count));
  PRECOND(cardsLeft >= 0 && cardsLeft <= constants::N_hand_card_count, std::format("left=[{}] max_left=[{}]", cardsLeft, constants::N_hand_card_count));

  // recurse until
  if (rankPosition == constants::N_rank_count) {
    if (cardsLeft != 0)
      return;

    std::array<int, constants::N_hand_card_count> ranks{};
    int cardIndex = 0;
    for (int rankIndex = 0; rankIndex < constants::N_rank_count; ++rankIndex)
      for (int copyIndex = 0; copyIndex < rankCounts[rankIndex]; ++copyIndex)
        ranks[cardIndex++] = rankIndex;

    ASSERT(cardIndex == constants::N_hand_card_count, std::format("n=[{}] expected=[{}]", cardIndex, constants::N_hand_card_count));

    const int hash = HashNQuinaryK(rankCounts.data(), constants::N_rank_count, constants::N_hand_card_count);
    ASSERT(hash >= 0 && hash < N_no_flush_table_size, std::format("hash=[{}] table_size=[{}]", hash, N_no_flush_table_size));
    noFlushTable[hash] = BestOf7NoFlush(ranks);
    return;
  }

  const int maxCount = std::min(constants::N_suit_count, cardsLeft);
  for (int count = 0; count <= maxCount; ++count) {
    rankCounts[rankPosition] = static_cast<std::uint8_t>(count);
    GenNoFlushTable(rankPosition + 1, cardsLeft - count, rankCounts, noFlushTable);
  }
  rankCounts[rankPosition] = 0;
}

void BuildFlushTable(std::array<std::uint32_t, N_flush_table_size> &flushTable) {
  ZoneScoped;
  const auto hasFiveOrMoreCards = [](std::uint32_t mask) { return std::popcount(mask) >= 5; };
  // Shifts the 5-bit window [top..top-4] down to bits 4..0 and checks if all 5 bits (0b11111 = 31) are set.
  const auto hasStraightEndingAt = [](std::uint32_t mask, int top) { return ((mask >> (top - 4)) & 31u) == 31u; };
  // Checks if Ace (bit 12) and 5-4-3-2 (bits 3..0) are all set: 0x100F = 0b1_0000_0000_1111.
  const auto hasWheelStraight = [](std::uint32_t mask) { return (mask & 0x100Fu) == 0x100Fu; };
  // Tests whether rank bit rankIndex is set in the 13-bit suit mask.
  const auto hasRankBit = [](std::uint32_t mask, int rankIndex) { return (mask & (1u << rankIndex)) != 0u; };

  // iterate through all 13bit numbers that make a flush
  for (std::uint32_t mask = 0; mask < N_flush_table_size; ++mask) {
    if (!hasFiveOrMoreCards(mask))
      continue;

    int straightFlushTop = -1;
    for (int top = constants::N_rank_count - 1; top >= 4; --top) {
      if (hasStraightEndingAt(mask, top)) {
        straightFlushTop = top;
        break;
      }
    }
    if (straightFlushTop < 0 && hasWheelStraight(mask))
      straightFlushTop = 3;

    if (straightFlushTop >= 0) {
      flushTable[mask] = (static_cast<std::uint32_t>(common::HandCategory::StraightFlush) << 20) | (static_cast<std::uint32_t>(straightFlushTop) << 16);
      continue;
    }

    std::uint32_t score = static_cast<std::uint32_t>(common::HandCategory::Flush) << 20;
    int shift = 16;
    int taken = 0;
    for (int rankIndex = constants::N_rank_count - 1; rankIndex >= 0 && taken < 5; --rankIndex) {
      if (hasRankBit(mask, rankIndex)) {
        score |= static_cast<std::uint32_t>(rankIndex) << shift;
        shift -= 4;
        ++taken;
      }
    }
    ASSERT(taken == 5, std::format("taken=[{}] mask=[{}]", taken, mask));
    flushTable[mask] = score;
  }
}

std::uint32_t Eval5NoFlush(std::span<const int, 5> ranks) {
  ZoneScoped;
  const auto isFullHouse = [](const std::array<int, constants::N_rank_count> &counts, const std::array<int, 5> &ordered) {
    return counts[ordered[0]] == 3 && counts[ordered[1]] == 2;
  };
  const auto isTwoPair = [](const std::array<int, constants::N_rank_count> &counts, const std::array<int, 5> &ordered) {
    return counts[ordered[0]] == 2 && counts[ordered[1]] == 2;
  };
  // Five distinct descending ranks starting with Ace (12) then Five (3) can only be A-5-4-3-2.
  const auto isWheelStraight = [](int distinctCount, const std::array<int, 5> &ordered) {
    return distinctCount == 5 && ordered[0] == 12 && ordered[1] == 3;
  };
  // With 5 distinct descending ranks, a span of 4 (high - low == 4) guarantees 5 consecutive ranks.
  const auto isStraight = [](int distinctCount, const std::array<int, 5> &ordered, bool wheel) {
    return distinctCount == 5 && (ordered[0] - ordered[4] == 4 || wheel);
  };

  // gather counts of each rank
  std::array<int, constants::N_rank_count> rankCounts{};
  for (int cardIndex = 0; cardIndex < 5; ++cardIndex) {
    PRECOND(ranks[cardIndex] >= 0 && ranks[cardIndex] < constants::N_rank_count, ranks[cardIndex]);
    rankCounts[ranks[cardIndex]]++;
    PRECOND(rankCounts[ranks[cardIndex]] <= constants::N_suit_count, rankCounts[ranks[cardIndex]]);
  }

  // ordered ranks by how often they appear, most meaningful/powerful rank first
  std::array<int, 5> orderedRanks{};
  int distinctCount = 0; // distinct ranks, by (count desc, rank desc)
  for (int targetCount = 4; targetCount >= 1; --targetCount)
    for (int rankIndex = constants::N_rank_count - 1; rankIndex >= 0; --rankIndex)
      if (rankCounts[rankIndex] == targetCount)
        orderedRanks[distinctCount++] = rankIndex;

  ASSERT(distinctCount >= 2 && distinctCount <= 5, "at least 2 distinct ranks when there are 5 cards");

  // find the category
  common::HandCategory category{};
  if (rankCounts[orderedRanks[0]] == 4)
    category = common::HandCategory::Quads;
  else if (isFullHouse(rankCounts, orderedRanks))
    category = common::HandCategory::FullHouse;
  else if (rankCounts[orderedRanks[0]] == 3)
    category = common::HandCategory::Trips;
  else if (isTwoPair(rankCounts, orderedRanks))
    category = common::HandCategory::TwoPair;
  else if (rankCounts[orderedRanks[0]] == 2)
    category = common::HandCategory::Pair;
  else {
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
  for (int slotIndex = 0; slotIndex < distinctCount; ++slotIndex)
    score |= static_cast<std::uint32_t>(orderedRanks[slotIndex]) << (16 - 4 * slotIndex);

  POSTCOND(common::GetCategory(score) == category, score);
  return score;
}

std::uint32_t BestOf7NoFlush(std::span<const int, constants::N_hand_card_count> ranks) {
  ZoneScoped;
  const auto isIncludedCard = [](int cardIndex, int skipFirst, int skipSecond) { return cardIndex != skipFirst && cardIndex != skipSecond; };

  std::uint32_t best = 0;
  for (int skipFirst = 0; skipFirst < constants::N_hand_card_count; ++skipFirst) {
    for (int skipSecond = skipFirst + 1; skipSecond < constants::N_hand_card_count; ++skipSecond) {
      std::array<int, 5> fiveCardRanks{};
      int handIndex = 0;
      for (int cardIndex = 0; cardIndex < constants::N_hand_card_count; ++cardIndex) {
        if (isIncludedCard(cardIndex, skipFirst, skipSecond))
          fiveCardRanks[handIndex++] = ranks[cardIndex];
      }
      ASSERT(handIndex == 5, handIndex);
      best = std::max(best, Eval5NoFlush(fiveCardRanks));
    }
  }
  POSTCOND(common::GetCategory(best) <= common::HandCategory::Quads, best);
  return best;
}

EvaluatorDpHash::Tables::Tables() {
  ZoneScoped;
  std::array<std::uint8_t, constants::N_rank_count> rankCounts{};
  {
    ZoneScopedN("GenNoFlushTable");
    GenNoFlushTable(0, constants::N_hand_card_count, rankCounts, noFlush);
  }
  BuildFlushTable(flush);
}

const EvaluatorDpHash::Tables &EvaluatorDpHash::GetTables() {
  ZoneScoped;
  static const Tables tables;
  return tables;
}

EvaluatorDpHash::EvaluatorDpHash() { (void)GetTables(); }

std::uint32_t EvaluatorDpHash::Evaluate(std::span<const Card> cards) {
  ZoneScoped;
  PRECOND(cards.size() == constants::N_hand_card_count, std::format("cards_size=[{}] expected=[{}]", cards.size(), constants::N_hand_card_count));
  // A suit forms a flush (or straight flush) iff at least 5 rank bits are set in its mask.
  const auto hasFlushInSuit = [](std::uint16_t mask) { return std::popcount(mask) >= 5; };

  const auto &tables = GetTables();
  std::array<std::uint8_t, constants::N_rank_count> rankCounts{};
  std::array<std::uint16_t, constants::N_suit_count> suitMask{};

  for (const Card &card : cards) {
    const int rankIndex = common::RankToIndex(card.rank);
    const int suitIndex = common::SuitToIndex(card.suit);
    PRECOND((suitMask[suitIndex] & (1u << rankIndex)) == 0,
            std::format("rank=[{}] suit=[{}]", static_cast<int>(card.rank), static_cast<int>(card.suit)));

    ++rankCounts[rankIndex];
    ASSERT(rankCounts[rankIndex] <= constants::N_suit_count, std::format("rank_idx=[{}] count=[{}]", rankIndex, rankCounts[rankIndex]));
    suitMask[suitIndex] |= static_cast<std::uint16_t>(1u << rankIndex);
  }

  for (int suitIndex = 0; suitIndex < constants::N_suit_count; ++suitIndex) {
    if (hasFlushInSuit(suitMask[suitIndex])) {
      ASSERT(suitMask[suitIndex] < N_flush_table_size, std::format("suit_mask=[{}] table_size=[{}]", suitMask[suitIndex], N_flush_table_size));
      const std::uint32_t score = tables.flush[suitMask[suitIndex]];
      POSTCOND(common::GetCategory(score) == common::HandCategory::Flush || common::GetCategory(score) == common::HandCategory::StraightFlush,
               std::format("score=[{}] category=[{}]", score, static_cast<int>(common::GetCategory(score))));
      return score;
    }
  }

  const int hash = HashNQuinaryK(rankCounts.data(), constants::N_rank_count, constants::N_hand_card_count);
  ASSERT(hash >= 0 && hash < N_no_flush_table_size, std::format("hash=[{}] table_size=[{}]", hash, N_no_flush_table_size));
  const std::uint32_t score = tables.noFlush[hash];
  POSTCOND(common::GetCategory(score) <= common::HandCategory::Quads, std::format("score=[{}] category=[{}]", score, static_cast<int>(common::GetCategory(score))));
  return score;
}

std::uint32_t EvaluatorDpHash::Evaluate(const std::pair<Card, Card> &holeCards, std::span<const Card> communityCards) {
  ZoneScoped;
  PRECOND(communityCards.size() == constants::N_hand_card_count - 2,
          std::format("community_cards_size=[{}] expected=[{}]", communityCards.size(), constants::N_hand_card_count - 2));
  const std::array<Card, constants::N_hand_card_count> hand{
      holeCards.first, holeCards.second, communityCards[0], communityCards[1], communityCards[2], communityCards[3], communityCards[4],
  };
  return Evaluate(hand);
}

} // namespace poker::evaluator::dp_hash
