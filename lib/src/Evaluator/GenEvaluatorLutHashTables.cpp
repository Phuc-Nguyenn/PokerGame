#include "Constants.hpp"
#include "Evaluator/Common.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <format>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

constexpr int N_no_flush_multiset_count = 49205;
constexpr int N_row_shift = 12;
constexpr std::uint32_t N_row_mask = (1u << N_row_shift) - 1u;
constexpr int N_offset_table_size = 8177;
constexpr int N_max_lut_capacity = 65536;
constexpr int N_flush_table_size = 1 << poker::constants::N_rank_count;
constexpr int N_max_row_entries = 25;
constexpr int N_occupied_word_count = (N_max_lut_capacity + 63) / 64;

constexpr std::array<std::uint32_t, poker::constants::N_rank_count> kRankWeights{
    0x000000u, 0x006001u, 0x00F000u, 0x038000u, 0x08F000u, 0x174005u, 0x364000u,
    0x418013u, 0x47602Eu, 0x477068u, 0x48A0E4u, 0x48D211u, 0x492493u,
};

consteval std::array<std::array<int, 6>, poker::constants::N_rank_count> MakeChooseTable() {
  std::array<std::array<int, 6>, poker::constants::N_rank_count> table{};
  for (int total = 0; total < poker::constants::N_rank_count; ++total) {
    table[total][0] = 1;
    for (int pick = 1; pick <= 5; ++pick) {
      table[total][pick] = total < pick ? 0 : (table[total - 1][pick - 1] + table[total - 1][pick]);
    }
  }
  return table;
}

constexpr std::array<std::array<int, 6>, poker::constants::N_rank_count> kChoose = MakeChooseTable();

std::uint16_t PackScore(const poker::evaluator::common::HandCategory category, const int subrank) {
  // Shift category by +1 so all valid scores are >= 4096 and 0 unambiguously marks unused LUT slots.
  return static_cast<std::uint16_t>(((static_cast<std::uint32_t>(category) + 1u) << 12) | static_cast<std::uint32_t>(subrank));
}

std::uint16_t EvalSevenNoFlushCompact(const std::array<std::uint8_t, poker::constants::N_rank_count> &rankCounts) {
  constexpr auto isFullHouse = [](const int tripsCount, const int pairCount) {
    return tripsCount >= 1 && (tripsCount >= 2 || pairCount >= 1);
  };
  constexpr auto hasStraightEndingAt = [](const std::uint32_t mask, const int topRank) {
    return ((mask >> (topRank - 4)) & 31u) == 31u;
  };
  constexpr auto hasWheelStraight = [](const std::uint32_t mask) { return (mask & 0x100Fu) == 0x100Fu; };

  std::uint32_t rankMask = 0u;
  int quadsRank = -1;
  int highTrips = -1;
  int lowTrips = -1;
  int tripsCount = 0;
  int highPair = -1;
  int lowPair = -1;
  int pairCount = 0;
  std::array<int, poker::constants::N_hand_card_count> singleRanks{};
  int singleCount = 0;

  for (int rankIndex = poker::constants::N_rank_count - 1; rankIndex >= 0; --rankIndex) {
    const std::uint8_t count = rankCounts[rankIndex];
    if (count == 0) {
      continue;
    }
    rankMask |= (1u << rankIndex);
    if (count == 1) {
      singleRanks[singleCount++] = rankIndex;
    } else if (count == 2) {
      if (pairCount == 0) {
        highPair = rankIndex;
      } else if (pairCount == 1) {
        lowPair = rankIndex;
      }
      ++pairCount;
    } else if (count == 3) {
      if (tripsCount == 0) {
        highTrips = rankIndex;
      } else {
        lowTrips = rankIndex;
      }
      ++tripsCount;
    } else {
      quadsRank = rankIndex;
    }
  }

  if (quadsRank >= 0) {
    for (int rankIndex = poker::constants::N_rank_count - 1; rankIndex >= 0; --rankIndex) {
      const bool isHighestKicker = rankCounts[rankIndex] > 0 && rankIndex != quadsRank;
      if (isHighestKicker) {
        return PackScore(poker::evaluator::common::HandCategory::Quads, (quadsRank * poker::constants::N_rank_count) + rankIndex);
      }
    }
  }

  if (isFullHouse(tripsCount, pairCount)) {
    const int bestPairRank = std::max(lowTrips, highPair);
    return PackScore(poker::evaluator::common::HandCategory::FullHouse, (highTrips * poker::constants::N_rank_count) + bestPairRank);
  }

  for (int topRank = poker::constants::N_rank_count - 1; topRank >= 4; --topRank) {
    if (hasStraightEndingAt(rankMask, topRank)) {
      return PackScore(poker::evaluator::common::HandCategory::Straight, topRank);
    }
  }
  if (hasWheelStraight(rankMask)) {
    return PackScore(poker::evaluator::common::HandCategory::Straight, 3);
  }

  if (tripsCount > 0) {
    const int combinatorialOffset = kChoose[singleRanks[0]][2] + singleRanks[1];
    return PackScore(poker::evaluator::common::HandCategory::Trips, (highTrips * 78) + combinatorialOffset);
  }

  if (pairCount >= 2) {
    for (int rankIndex = poker::constants::N_rank_count - 1; rankIndex >= 0; --rankIndex) {
      const bool isValidKicker = rankCounts[rankIndex] > 0 && rankIndex != highPair && rankIndex != lowPair;
      if (isValidKicker) {
        const int pairRankIndex = kChoose[highPair][2] + lowPair;
        return PackScore(poker::evaluator::common::HandCategory::TwoPair, (pairRankIndex * poker::constants::N_rank_count) + rankIndex);
      }
    }
  }

  if (pairCount == 1) {
    const int kickerIndex = kChoose[singleRanks[0]][3] + kChoose[singleRanks[1]][2] + singleRanks[2];
    return PackScore(poker::evaluator::common::HandCategory::Pair, (highPair * 286) + kickerIndex);
  }

  const int highCardIndex =
      kChoose[singleRanks[0]][5] + kChoose[singleRanks[1]][4] + kChoose[singleRanks[2]][3] + kChoose[singleRanks[3]][2] + singleRanks[4];
  return PackScore(poker::evaluator::common::HandCategory::HighCard, highCardIndex);
}

std::array<std::uint16_t, N_flush_table_size> BuildFlushTable() {
  constexpr auto hasLessThanFiveCards = [](const std::uint32_t mask) { return std::popcount(mask) < 5; };
  constexpr auto hasStraightEndingAt = [](const std::uint32_t mask, const int topRank) {
    return ((mask >> (topRank - 4)) & 31u) == 31u;
  };
  constexpr auto hasWheelStraight = [](const std::uint32_t mask) { return (mask & 0x100Fu) == 0x100Fu; };
  constexpr auto hasRankBit = [](const std::uint32_t mask, const int rankIndex) { return (mask & (1u << rankIndex)) != 0u; };

  std::array<std::uint16_t, N_flush_table_size> flushTable{};
  for (std::uint32_t mask = 0; mask < N_flush_table_size; ++mask) {
    if (hasLessThanFiveCards(mask)) {
      continue;
    }

    int straightFlushTop = -1;
    for (int topRank = poker::constants::N_rank_count - 1; topRank >= 4; --topRank) {
      if (hasStraightEndingAt(mask, topRank)) {
        straightFlushTop = topRank;
        break;
      }
    }
    if (straightFlushTop < 0 && hasWheelStraight(mask)) {
      straightFlushTop = 3;
    }

    if (straightFlushTop >= 0) {
      flushTable[mask] = PackScore(poker::evaluator::common::HandCategory::StraightFlush, straightFlushTop);
      continue;
    }

    std::array<int, 5> topFiveRanks{};
    int takenCount = 0;
    for (int rankIndex = poker::constants::N_rank_count - 1; rankIndex >= 0 && takenCount < 5; --rankIndex) {
      if (hasRankBit(mask, rankIndex)) {
        topFiveRanks[takenCount++] = rankIndex;
      }
    }
    const int flushSubrank = kChoose[topFiveRanks[0]][5] + kChoose[topFiveRanks[1]][4] + kChoose[topFiveRanks[2]][3] +
                             kChoose[topFiveRanks[3]][2] + topFiveRanks[4];
    flushTable[mask] = PackScore(poker::evaluator::common::HandCategory::Flush, flushSubrank);
  }
  return flushTable;
}

void EnumerateRankMultisets(const int rankPosition, const int cardsLeft, const std::uint32_t currentKey,
                            std::array<std::uint8_t, poker::constants::N_rank_count> &rankCounts,
                            std::vector<std::uint32_t> &handKeys, std::vector<std::uint16_t> &handScores,
                            std::array<std::uint16_t, N_offset_table_size> &rowCounts) {
  if (cardsLeft == 0) {
    handKeys.push_back(currentKey);
    handScores.push_back(EvalSevenNoFlushCompact(rankCounts));
    ++rowCounts[currentKey >> N_row_shift];
    return;
  }
  if (rankPosition == poker::constants::N_rank_count) {
    return;
  }

  const int remainingRanks = poker::constants::N_rank_count - 1 - rankPosition;
  const int minCount = std::max(0, cardsLeft - (poker::constants::N_suit_count * remainingRanks));
  const int maxCount = std::min(poker::constants::N_suit_count, cardsLeft);
  const std::uint32_t rankWeight = kRankWeights[rankPosition];
  for (int count = minCount; count <= maxCount; ++count) {
    rankCounts[rankPosition] = static_cast<std::uint8_t>(count);
    EnumerateRankMultisets(rankPosition + 1, cardsLeft - count, currentKey + (static_cast<std::uint32_t>(count) * rankWeight),
                           rankCounts, handKeys, handScores, rowCounts);
  }
  rankCounts[rankPosition] = 0;
}

template <typename ArrayType> void WriteFormattedArray(std::ofstream &output, const char *declaration, const ArrayType &values) {
  output << declaration << "{\n";
  for (std::size_t entryIndex = 0; entryIndex < values.size(); ++entryIndex) {
    if ((entryIndex % 16u) == 0u) {
      output << "    ";
    }
    output << std::format("0x{:X}u", static_cast<std::uint32_t>(values[entryIndex]));
    if (entryIndex + 1u < values.size()) {
      output << ((entryIndex % 16u) == 15u ? ",\n" : ", ");
    }
  }
  output << "\n};\n\n";
}

} // namespace

int main(int argc, char **argv) {
  constexpr auto isInvalidFlushScore = [](const std::uint16_t score) {
    const std::uint32_t shiftedCategory = static_cast<std::uint32_t>(score) >> 12;
    return shiftedCategory != 6u && shiftedCategory != 9u;
  };
  constexpr auto hasFiveOrMoreCards = [](const std::uint32_t mask) { return std::popcount(mask) >= 5; };

  if (argc != 2) {
    std::cerr << "Usage: gen_evaluator_lut_hash_tables <output_header_path>\n";
    return 1;
  }

  std::vector<std::uint32_t> handKeys;
  std::vector<std::uint16_t> handScores;
  handKeys.reserve(N_no_flush_multiset_count);
  handScores.reserve(N_no_flush_multiset_count);
  std::array<std::uint16_t, N_offset_table_size> rowCounts{};
  std::array<std::uint8_t, poker::constants::N_rank_count> rankCounts{};

  EnumerateRankMultisets(0, poker::constants::N_hand_card_count, 0u, rankCounts, handKeys, handScores, rowCounts);
  if (handKeys.size() != N_no_flush_multiset_count) {
    std::cerr << "Expected 49205 7-card rank multisets, got " << handKeys.size() << '\n';
    return 1;
  }

  std::array<int, N_offset_table_size + 1> rowStarts{};
  for (int rowIndex = 0; rowIndex < N_offset_table_size; ++rowIndex) {
    rowStarts[rowIndex + 1] = rowStarts[rowIndex] + rowCounts[rowIndex];
  }

  std::array<int, N_offset_table_size> rowWriteOffsets{};
  for (int rowIndex = 0; rowIndex < N_offset_table_size; ++rowIndex) {
    rowWriteOffsets[rowIndex] = rowStarts[rowIndex];
  }

  std::vector<std::uint16_t> csrColumns(N_no_flush_multiset_count);
  std::vector<std::uint16_t> csrScores(N_no_flush_multiset_count);
  for (int handIndex = 0; handIndex < N_no_flush_multiset_count; ++handIndex) {
    const std::uint32_t handKey = handKeys[handIndex];
    const int rowIndex = static_cast<int>(handKey >> N_row_shift);
    const int writePos = rowWriteOffsets[rowIndex]++;
    csrColumns[writePos] = static_cast<std::uint16_t>(handKey & N_row_mask);
    csrScores[writePos] = handScores[handIndex];
  }

  for (int rowIndex = 0; rowIndex < N_offset_table_size; ++rowIndex) {
    const int rowBegin = rowStarts[rowIndex];
    const int rowEnd = rowStarts[rowIndex + 1];
    for (int entryIndex = rowBegin + 1; entryIndex < rowEnd; ++entryIndex) {
      const std::uint16_t keyColumn = csrColumns[entryIndex];
      const std::uint16_t keyScore = csrScores[entryIndex];
      int shiftIndex = entryIndex - 1;
      while (shiftIndex >= rowBegin && csrColumns[shiftIndex] > keyColumn) {
        csrColumns[shiftIndex + 1] = csrColumns[shiftIndex];
        csrScores[shiftIndex + 1] = csrScores[shiftIndex];
        --shiftIndex;
      }
      csrColumns[shiftIndex + 1] = keyColumn;
      csrScores[shiftIndex + 1] = keyScore;
    }
  }

  std::array<int, N_max_row_entries + 1> lengthBucketCounts{};
  int nonEmptyRowCount = 0;
  for (int rowIndex = 0; rowIndex < N_offset_table_size; ++rowIndex) {
    const int rowLength = rowCounts[rowIndex];
    if (rowLength > 0) {
      ++lengthBucketCounts[rowLength];
      ++nonEmptyRowCount;
    }
  }

  std::array<int, N_max_row_entries + 1> lengthBucketStarts{};
  int runningOffset = 0;
  for (int rowLength = N_max_row_entries; rowLength >= 1; --rowLength) {
    lengthBucketStarts[rowLength] = runningOffset;
    runningOffset += lengthBucketCounts[rowLength];
  }

  std::vector<std::uint16_t> orderedRows(nonEmptyRowCount);
  for (int rowIndex = 0; rowIndex < N_offset_table_size; ++rowIndex) {
    const int rowLength = rowCounts[rowIndex];
    if (rowLength > 0) {
      orderedRows[lengthBucketStarts[rowLength]++] = static_cast<std::uint16_t>(rowIndex);
    }
  }

  std::array<std::uint16_t, N_offset_table_size> offsets{};
  std::vector<std::uint16_t> noFlushLut(N_max_lut_capacity, 0u);
  std::array<std::uint64_t, N_occupied_word_count> occupiedBits{};
  int firstNonFullWord = 0;
  int maxWrittenIndex = 0;
  int maxOffset = 0;
  constexpr std::uint64_t fullWord = ~std::uint64_t{0};

  for (int orderIndex = 0; orderIndex < nonEmptyRowCount; ++orderIndex) {
    const int rowIndex = orderedRows[orderIndex];
    const int rowBegin = rowStarts[rowIndex];
    const int rowEnd = rowStarts[rowIndex + 1];
    const int firstColumn = csrColumns[rowBegin];
    const int minWordForFirstColumn = firstColumn >> 6;

    while (firstNonFullWord < N_occupied_word_count && occupiedBits[firstNonFullWord] == fullWord) {
      ++firstNonFullWord;
    }

    int wordIndex = std::max(firstNonFullWord, minWordForFirstColumn);
    bool placed = false;
    while (!placed) {
      if (wordIndex >= N_occupied_word_count) {
        std::cerr << "NoFlush LUT capacity exceeded during full displacement packing\n";
        return 1;
      }
      std::uint64_t freeBits = ~occupiedBits[wordIndex];
      if (wordIndex == minWordForFirstColumn) {
        freeBits &= (fullWord << (firstColumn & 63));
      }

      while (freeBits != 0u) {
        const int bitIndex = std::countr_zero(freeBits);
        freeBits &= (freeBits - 1u);
        const int targetPos = (wordIndex << 6) + bitIndex;
        const int offset = targetPos - firstColumn;
        if (offset + csrColumns[rowEnd - 1] >= N_max_lut_capacity) {
          std::cerr << "NoFlush LUT offset exceeds uint16 capacity\n";
          return 1;
        }

        bool fits = true;
        for (int entryIndex = rowBegin + 1; entryIndex < rowEnd; ++entryIndex) {
          const std::uint16_t existing = noFlushLut[offset + csrColumns[entryIndex]];
          const bool hasCollision = existing != 0u && existing != csrScores[entryIndex];
          if (hasCollision) {
            fits = false;
            break;
          }
        }

        if (fits) {
          for (int entryIndex = rowBegin; entryIndex < rowEnd; ++entryIndex) {
            const int writePos = offset + csrColumns[entryIndex];
            noFlushLut[writePos] = csrScores[entryIndex];
            occupiedBits[writePos >> 6] |= (std::uint64_t{1} << (writePos & 63));
            maxWrittenIndex = std::max(maxWrittenIndex, writePos);
          }
          offsets[rowIndex] = static_cast<std::uint16_t>(offset);
          maxOffset = std::max(maxOffset, offset);
          placed = true;
          break;
        }
      }
      ++wordIndex;
    }
  }

  const std::size_t usedLutSize = static_cast<std::size_t>(maxWrittenIndex + 1);
  noFlushLut.resize(usedLutSize);

  for (int handIndex = 0; handIndex < N_no_flush_multiset_count; ++handIndex) {
    const std::uint32_t handKey = handKeys[handIndex];
    const std::size_t lutIndex = static_cast<std::size_t>(handKey & N_row_mask) + offsets[handKey >> N_row_shift];
    if (lutIndex >= usedLutSize || noFlushLut[lutIndex] != handScores[handIndex]) {
      std::cerr << "Self-verification failed on multiset " << handIndex << '\n';
      return 1;
    }
  }

  const std::array<std::uint16_t, N_flush_table_size> flushLut = BuildFlushTable();
  for (std::uint32_t mask = 0; mask < N_flush_table_size; ++mask) {
    if (hasFiveOrMoreCards(mask) && isInvalidFlushScore(flushLut[mask])) {
      std::cerr << "Self-verification failed on flush mask " << mask << '\n';
      return 1;
    }
  }

  std::ofstream output(argv[1], std::ios::out | std::ios::trunc);
  if (!output.is_open()) {
    std::cerr << "Failed to open output file: " << argv[1] << '\n';
    return 1;
  }

  output << "#pragma once\n\n";
  output << "#include <array>\n";
  output << "#include <cstdint>\n\n";
  output << "namespace poker::evaluator::lut_hash::generated {\n\n";
  output << std::format("constexpr int N_row_shift = {};\n", N_row_shift);
  output << std::format("constexpr std::uint32_t N_row_mask = 0x{:X}u;\n", N_row_mask);
  output << std::format("constexpr int N_offset_table_size = {};\n", N_offset_table_size);
  output << std::format("constexpr int N_no_flush_lut_size = {};\n", usedLutSize);
  output << std::format("constexpr int N_flush_table_size = {};\n\n", N_flush_table_size);

  WriteFormattedArray(output, "inline constexpr std::array<std::uint32_t, 13> kRankWeights", kRankWeights);
  WriteFormattedArray(output, "inline constexpr std::array<std::uint16_t, N_offset_table_size> kOffsets", offsets);
  WriteFormattedArray(output, "inline constexpr std::array<std::uint16_t, N_no_flush_lut_size> kNoFlushLut", noFlushLut);
  WriteFormattedArray(output, "inline constexpr std::array<std::uint16_t, N_flush_table_size> kFlushLut", flushLut);

  output << "} // namespace poker::evaluator::lut_hash::generated\n";
  output.flush();
  if (!output.good()) {
    std::cerr << "Failed while writing output file: " << argv[1] << '\n';
    return 1;
  }

  const std::size_t totalBytes = (offsets.size() * sizeof(std::uint16_t)) + (noFlushLut.size() * sizeof(std::uint16_t)) +
                                 (flushLut.size() * sizeof(std::uint16_t));
  std::cout << std::format("Generated EvaluatorLutHashTables.hpp: offsets={} noFlush={} maxOffset={} flush={} totalBytes={}\n",
                           offsets.size(), noFlushLut.size(), maxOffset, flushLut.size(), totalBytes);
  return 0;
}
