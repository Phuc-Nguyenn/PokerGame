#include "Constants.hpp"
#include "Evaluator/Common.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <expected>
#include <format>
#include <fstream>
#include <iostream>
#include <numeric>
#include <ranges>
#include <span>
#include <string>
#include <vector>

namespace {

constexpr int noFlushMultisetCount = 49205;
constexpr int rowShift = 12;
constexpr std::uint32_t rowMask = (1u << rowShift) - 1u;
constexpr int offsetTableSize = 8177;
constexpr int maxLutCapacity = 65536;
constexpr int flushTableSize = 1 << poker::constants::rankCount;
constexpr int maxRowEntries = 25;
constexpr int occupiedWordCount = (maxLutCapacity + 63) / 64;

constexpr std::array<std::uint32_t, poker::constants::rankCount> rankWeights{
    0x000000u, 0x006001u, 0x00F000u, 0x038000u, 0x08F000u, 0x174005u, 0x364000u,
    0x418013u, 0x47602Eu, 0x477068u, 0x48A0E4u, 0x48D211u, 0x492493u,
};

struct RowEntry {
  std::uint16_t column{};
  std::uint16_t score{};
};

consteval std::array<std::array<std::uint16_t, 6>, poker::constants::rankCount> MakeChooseTable() {
  std::array<std::array<std::uint16_t, 6>, poker::constants::rankCount> table{};
  for (const int total : std::views::iota(0, poker::constants::rankCount)) {
    const auto totalIndex = static_cast<std::size_t>(total);
    table[totalIndex][0] = 1;
    for (const int pick : std::views::iota(1, 6)) {
      const auto pickIndex = static_cast<std::size_t>(pick);
      table[totalIndex][pickIndex] =
          total < pick ? std::uint16_t{0} : static_cast<std::uint16_t>(table[totalIndex - 1][pickIndex - 1] + table[totalIndex - 1][pickIndex]);
    }
  }
  return table;
}

constexpr std::array<std::array<std::uint16_t, 6>, poker::constants::rankCount> chooseTable = MakeChooseTable();

std::uint16_t PackScore(const poker::evaluator::common::HandCategory category, const int subrank) {
  // Shift category by +1 so valid scores are >= 4096 and 0 marks unused LUT slots.
  return static_cast<std::uint16_t>(((static_cast<std::uint32_t>(category) + 1u) << 12) | static_cast<std::uint32_t>(subrank));
}

std::uint16_t EvalSevenNoFlushCompact(const std::array<std::uint8_t, poker::constants::rankCount> &rankCounts) {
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
  std::array<std::uint8_t, poker::constants::handCardCount> singleRanks{};
  int singleCount = 0;

  for (const int rankIndex : std::views::iota(0, poker::constants::rankCount) | std::views::reverse) {
    const std::uint8_t count = rankCounts[static_cast<std::size_t>(rankIndex)];
    if (count == 0) {
      continue;
    }
    rankMask |= (1u << rankIndex);
    if (count == 1) {
      singleRanks[static_cast<std::size_t>(singleCount++)] = static_cast<std::uint8_t>(rankIndex);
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

  const auto descendingRanks = std::views::iota(0, poker::constants::rankCount) | std::views::reverse;

  if (quadsRank >= 0) {
    const auto isHighestKicker = [&rankCounts, quadsRank](const int rankIndex) {
      return rankCounts[static_cast<std::size_t>(rankIndex)] > 0 && rankIndex != quadsRank;
    };
    const auto kickerIterator = std::ranges::find_if(descendingRanks, isHighestKicker);
    if (kickerIterator != descendingRanks.end()) {
      return PackScore(poker::evaluator::common::HandCategory::Quads, (quadsRank * poker::constants::rankCount) + *kickerIterator);
    }
  }

  if (isFullHouse(tripsCount, pairCount)) {
    const int bestPairRank = std::max(lowTrips, highPair);
    return PackScore(poker::evaluator::common::HandCategory::FullHouse, (highTrips * poker::constants::rankCount) + bestPairRank);
  }

  const auto straightCandidates = std::views::iota(4, poker::constants::rankCount) | std::views::reverse;
  const auto straightIterator =
      std::ranges::find_if(straightCandidates, [rankMask, hasStraightEndingAt](const int topRank) { return hasStraightEndingAt(rankMask, topRank); });
  if (straightIterator != straightCandidates.end()) {
    return PackScore(poker::evaluator::common::HandCategory::Straight, *straightIterator);
  }
  if (hasWheelStraight(rankMask)) {
    return PackScore(poker::evaluator::common::HandCategory::Straight, 3);
  }

  if (tripsCount > 0) {
    const int combinatorialOffset = chooseTable[singleRanks[0]][2] + singleRanks[1];
    return PackScore(poker::evaluator::common::HandCategory::Trips, (highTrips * 78) + combinatorialOffset);
  }

  if (pairCount >= 2) {
    const auto isValidKicker = [&rankCounts, highPair, lowPair](const int rankIndex) {
      return rankCounts[static_cast<std::size_t>(rankIndex)] > 0 && rankIndex != highPair && rankIndex != lowPair;
    };
    const auto kickerIterator = std::ranges::find_if(descendingRanks, isValidKicker);
    if (kickerIterator != descendingRanks.end()) {
      const int pairRankIndex = chooseTable[static_cast<std::size_t>(highPair)][2] + lowPair;
      return PackScore(poker::evaluator::common::HandCategory::TwoPair, (pairRankIndex * poker::constants::rankCount) + *kickerIterator);
    }
  }

  if (pairCount == 1) {
    const int kickerIndex = chooseTable[singleRanks[0]][3] + chooseTable[singleRanks[1]][2] + singleRanks[2];
    return PackScore(poker::evaluator::common::HandCategory::Pair, (highPair * 286) + kickerIndex);
  }

  const int highCardIndex = chooseTable[singleRanks[0]][5] + chooseTable[singleRanks[1]][4] + chooseTable[singleRanks[2]][3] +
                            chooseTable[singleRanks[3]][2] + singleRanks[4];
  return PackScore(poker::evaluator::common::HandCategory::HighCard, highCardIndex);
}

std::array<std::uint16_t, flushTableSize> BuildFlushTable() {
  constexpr auto hasLessThanFiveCards = [](const std::uint32_t mask) { return std::popcount(mask) < 5; };
  constexpr auto hasStraightEndingAt = [](const std::uint32_t mask, const int topRank) {
    return ((mask >> (topRank - 4)) & 31u) == 31u;
  };
  constexpr auto hasWheelStraight = [](const std::uint32_t mask) { return (mask & 0x100Fu) == 0x100Fu; };
  constexpr auto hasRankBit = [](const std::uint32_t mask, const int rankIndex) { return (mask & (1u << rankIndex)) != 0u; };

  std::array<std::uint16_t, flushTableSize> flushTable{};
  for (const std::uint32_t mask : std::views::iota(0u, static_cast<std::uint32_t>(flushTableSize))) {
    if (hasLessThanFiveCards(mask)) {
      continue;
    }

    const auto straightCandidates = std::views::iota(4, poker::constants::rankCount) | std::views::reverse;
    const auto straightIterator =
        std::ranges::find_if(straightCandidates, [mask, hasStraightEndingAt](const int topRank) { return hasStraightEndingAt(mask, topRank); });
    int straightFlushTop = straightIterator != straightCandidates.end() ? *straightIterator : -1;
    if (straightFlushTop < 0 && hasWheelStraight(mask)) {
      straightFlushTop = 3;
    }

    if (straightFlushTop >= 0) {
      flushTable[mask] = PackScore(poker::evaluator::common::HandCategory::StraightFlush, straightFlushTop);
      continue;
    }

    std::array<std::uint8_t, 5> topFiveRanks{};
    int takenCount = 0;
    const auto descendingRanks = std::views::iota(0, poker::constants::rankCount) | std::views::reverse;
    const auto isPresentRank = [mask, hasRankBit](const int rankIndex) { return hasRankBit(mask, rankIndex); };
    for (const int rankIndex : descendingRanks | std::views::filter(isPresentRank) | std::views::take(5)) {
      topFiveRanks[static_cast<std::size_t>(takenCount++)] = static_cast<std::uint8_t>(rankIndex);
    }
    const int flushSubrank = chooseTable[topFiveRanks[0]][5] + chooseTable[topFiveRanks[1]][4] + chooseTable[topFiveRanks[2]][3] +
                             chooseTable[topFiveRanks[3]][2] + topFiveRanks[4];
    flushTable[mask] = PackScore(poker::evaluator::common::HandCategory::Flush, flushSubrank);
  }
  return flushTable;
}

struct RankMultisetData {
  std::vector<std::uint32_t> handKeys{};
  std::vector<std::uint16_t> handScores{};
  std::array<std::uint16_t, offsetTableSize> rowCounts{};
};

struct PackedNoFlushLut {
  std::array<std::uint16_t, offsetTableSize> offsets{};
  std::vector<std::uint16_t> noFlushLut{};
  int maxOffset{};
};

RankMultisetData EnumerateAllRankMultisets() {
  RankMultisetData data{};
  data.handKeys.reserve(noFlushMultisetCount);
  data.handScores.reserve(noFlushMultisetCount);
  std::array<std::uint8_t, poker::constants::rankCount> rankCounts{};

  const auto enumerate = [&](this const auto &self, const int rankPosition, const int cardsLeft, const std::uint32_t currentKey) -> void {
    if (cardsLeft == 0) {
      data.handKeys.push_back(currentKey);
      data.handScores.push_back(EvalSevenNoFlushCompact(rankCounts));
      ++data.rowCounts[currentKey >> rowShift];
      return;
    }
    if (rankPosition == poker::constants::rankCount) {
      return;
    }

    const int remainingRanks = poker::constants::rankCount - 1 - rankPosition;
    const int minCount = std::max(0, cardsLeft - (poker::constants::suitCount * remainingRanks));
    const int maxCount = std::min(poker::constants::suitCount, cardsLeft);
    const std::uint32_t rankWeight = rankWeights[static_cast<std::size_t>(rankPosition)];
    for (const int count : std::views::iota(minCount, maxCount + 1)) {
      rankCounts[static_cast<std::size_t>(rankPosition)] = static_cast<std::uint8_t>(count);
      self(rankPosition + 1, cardsLeft - count, currentKey + (static_cast<std::uint32_t>(count) * rankWeight));
    }
    rankCounts[static_cast<std::size_t>(rankPosition)] = 0;
  };

  enumerate(0, poker::constants::handCardCount, 0u);
  return data;
}

std::expected<PackedNoFlushLut, std::string> PackNoFlushLut(const RankMultisetData &multisets) {
  std::array<std::uint16_t, offsetTableSize + 1> rowStarts{};
  std::exclusive_scan(multisets.rowCounts.begin(), multisets.rowCounts.end(), rowStarts.begin(), std::uint16_t{0});
  rowStarts[offsetTableSize] = static_cast<std::uint16_t>(rowStarts[offsetTableSize - 1] + multisets.rowCounts[offsetTableSize - 1]);

  std::array<std::uint16_t, offsetTableSize> rowWriteOffsets{};
  std::ranges::copy(std::span<const std::uint16_t>{rowStarts.data(), offsetTableSize}, rowWriteOffsets.begin());

  std::vector<RowEntry> csrEntries(noFlushMultisetCount);
  for (const auto [handIndex, handKey] : std::views::enumerate(multisets.handKeys)) {
    const auto rowIndex = static_cast<std::size_t>(handKey >> rowShift);
    const std::size_t writePos = rowWriteOffsets[rowIndex]++;
    csrEntries[writePos] = RowEntry{
        .column = static_cast<std::uint16_t>(handKey & rowMask),
        .score = multisets.handScores[static_cast<std::size_t>(handIndex)],
    };
  }

  for (const std::size_t rowIndex : std::views::iota(std::size_t{0}, static_cast<std::size_t>(offsetTableSize))) {
    const std::size_t rowBegin = rowStarts[rowIndex];
    const std::size_t rowLength = rowStarts[rowIndex + 1] - rowBegin;
    std::ranges::sort(std::span<RowEntry>{csrEntries.data() + rowBegin, rowLength}, {}, &RowEntry::column);
  }

  std::array<std::uint16_t, maxRowEntries + 1> lengthBucketCounts{};
  int nonEmptyRowCount = 0;
  for (const std::uint16_t rowLength : multisets.rowCounts) {
    if (rowLength > 0) {
      ++lengthBucketCounts[rowLength];
      ++nonEmptyRowCount;
    }
  }

  std::array<std::uint16_t, maxRowEntries + 1> lengthBucketStarts{};
  std::uint16_t runningOffset = 0;
  for (const int rowLength : std::views::iota(1, maxRowEntries + 1) | std::views::reverse) {
    const auto bucketIndex = static_cast<std::size_t>(rowLength);
    lengthBucketStarts[bucketIndex] = runningOffset;
    runningOffset = static_cast<std::uint16_t>(runningOffset + lengthBucketCounts[bucketIndex]);
  }

  std::vector<std::uint16_t> orderedRows(static_cast<std::size_t>(nonEmptyRowCount));
  for (const auto [rowIndex, rowLength] : std::views::enumerate(multisets.rowCounts)) {
    if (rowLength > 0) {
      orderedRows[lengthBucketStarts[rowLength]++] = static_cast<std::uint16_t>(rowIndex);
    }
  }

  PackedNoFlushLut packed{};
  packed.noFlushLut.assign(maxLutCapacity, 0u);
  std::array<std::uint64_t, occupiedWordCount> occupiedBits{};
  int firstNonFullWord = 0;
  int maxWrittenIndex = 0;
  constexpr std::uint64_t fullWord = ~std::uint64_t{0};

  for (const std::uint16_t rowIndexValue : orderedRows) {
    const auto rowIndex = static_cast<std::size_t>(rowIndexValue);
    const std::size_t rowBegin = rowStarts[rowIndex];
    const std::size_t rowEnd = rowStarts[rowIndex + 1];
    const int firstColumn = csrEntries[rowBegin].column;
    const int minWordForFirstColumn = firstColumn >> 6;

    while (firstNonFullWord < occupiedWordCount && occupiedBits[static_cast<std::size_t>(firstNonFullWord)] == fullWord) {
      ++firstNonFullWord;
    }

    int wordIndex = std::max(firstNonFullWord, minWordForFirstColumn);
    bool placed = false;
    while (!placed) {
      if (wordIndex >= occupiedWordCount) {
        return std::unexpected("NoFlush LUT capacity exceeded during full displacement packing");
      }
      std::uint64_t freeBits = ~occupiedBits[static_cast<std::size_t>(wordIndex)];
      if (wordIndex == minWordForFirstColumn) {
        freeBits &= (fullWord << (firstColumn & 63));
      }

      while (freeBits != 0u) {
        const int bitIndex = std::countr_zero(freeBits);
        freeBits &= (freeBits - 1u);
        const int targetPos = (wordIndex << 6) + bitIndex;
        const int offset = targetPos - firstColumn;
        if (offset + csrEntries[rowEnd - 1].column >= maxLutCapacity) {
          return std::unexpected("NoFlush LUT offset exceeds uint16 capacity");
        }

        const auto rowTail = std::span<const RowEntry>{csrEntries.data() + rowBegin + 1, rowEnd - rowBegin - 1};
        const auto hasCollision = [&packed, offset](const RowEntry entry) {
          const std::uint16_t existing = packed.noFlushLut[static_cast<std::size_t>(offset + entry.column)];
          return existing != 0u && existing != entry.score;
        };

        if (!std::ranges::any_of(rowTail, hasCollision)) {
          const auto fullRow = std::span<const RowEntry>{csrEntries.data() + rowBegin, rowEnd - rowBegin};
          for (const RowEntry entry : fullRow) {
            const int writePos = offset + entry.column;
            packed.noFlushLut[static_cast<std::size_t>(writePos)] = entry.score;
            occupiedBits[static_cast<std::size_t>(writePos >> 6)] |= (std::uint64_t{1} << (writePos & 63));
            maxWrittenIndex = std::max(maxWrittenIndex, writePos);
          }
          packed.offsets[rowIndex] = static_cast<std::uint16_t>(offset);
          packed.maxOffset = std::max(packed.maxOffset, offset);
          placed = true;
          break;
        }
      }
      ++wordIndex;
    }
  }

  const std::size_t usedLutSize = static_cast<std::size_t>(maxWrittenIndex + 1);
  packed.noFlushLut.resize(usedLutSize);

  for (const auto [handIndex, handKey] : std::views::enumerate(multisets.handKeys)) {
    const std::size_t lutIndex = static_cast<std::size_t>(handKey & rowMask) + packed.offsets[handKey >> rowShift];
    if (lutIndex >= usedLutSize || packed.noFlushLut[lutIndex] != multisets.handScores[static_cast<std::size_t>(handIndex)]) {
      return std::unexpected(std::format("Self-verification failed on multiset {}", handIndex));
    }
  }

  return packed;
}

std::expected<void, std::string> VerifyFlushLut(const std::array<std::uint16_t, flushTableSize> &flushLut) {
  constexpr auto isInvalidFlushScore = [](const std::uint16_t score) {
    const std::uint32_t shiftedCategory = static_cast<std::uint32_t>(score) >> 12;
    return shiftedCategory != 6u && shiftedCategory != 9u;
  };
  constexpr auto hasFiveOrMoreCards = [](const std::uint32_t mask) { return std::popcount(mask) >= 5; };

  for (const std::uint32_t mask : std::views::iota(0u, static_cast<std::uint32_t>(flushTableSize))) {
    if (hasFiveOrMoreCards(mask) && isInvalidFlushScore(flushLut[mask])) {
      return std::unexpected(std::format("Self-verification failed on flush mask {}", mask));
    }
  }
  return {};
}

template <typename ArrayType> void WriteFormattedArray(std::ofstream &output, const char *declaration, const ArrayType &values) {
  output << declaration << "{\n";
  for (const auto [entryIndex, entryValue] : std::views::enumerate(values)) {
    const auto unsignedIndex = static_cast<std::size_t>(entryIndex);
    if ((unsignedIndex % 16u) == 0u) {
      output << "    ";
    }
    output << std::format("0x{:X}u", static_cast<std::uint32_t>(entryValue));
    if (unsignedIndex + 1u < values.size()) {
      output << ((unsignedIndex % 16u) == 15u ? ",\n" : ", ");
    }
  }
  output << "\n};\n\n";
}

}

int main(const int argc, char **argv) {
  if (argc != 2) {
    std::cerr << "Usage: gen_evaluator_lut_hash_tables <output_header_path>\n";
    return 1;
  }

  const RankMultisetData multisets = EnumerateAllRankMultisets();
  if (multisets.handKeys.size() != noFlushMultisetCount) {
    std::cerr << "Expected 49205 7-card rank multisets, got " << multisets.handKeys.size() << '\n';
    return 1;
  }

  const auto packedResult = PackNoFlushLut(multisets);
  if (!packedResult) {
    std::cerr << packedResult.error() << '\n';
    return 1;
  }

  const std::array<std::uint16_t, flushTableSize> flushLut = BuildFlushTable();
  if (const auto verifyResult = VerifyFlushLut(flushLut); !verifyResult) {
    std::cerr << verifyResult.error() << '\n';
    return 1;
  }

  const auto &[offsets, noFlushLut, maxOffset] = *packedResult;

  std::ofstream output(argv[1], std::ios::out | std::ios::trunc);
  if (!output.is_open()) {
    std::cerr << "Failed to open output file: " << argv[1] << '\n';
    return 1;
  }

  output << "#pragma once\n\n";
  output << "#include <array>\n";
  output << "#include <cstdint>\n\n";
  output << "namespace poker::evaluator::lut_hash::generated {\n\n";
  output << std::format("constexpr int rowShift = {};\n", rowShift);
  output << std::format("constexpr std::uint32_t rowMask = 0x{:X}u;\n", rowMask);
  output << std::format("constexpr int offsetTableSize = {};\n", offsetTableSize);
  output << std::format("constexpr int noFlushLutSize = {};\n", noFlushLut.size());
  output << std::format("constexpr int flushTableSize = {};\n\n", flushTableSize);

  WriteFormattedArray(output, "inline constexpr std::array<std::uint32_t, 13> rankWeights", rankWeights);
  WriteFormattedArray(output, "inline constexpr std::array<std::uint16_t, offsetTableSize> offsets", offsets);
  WriteFormattedArray(output, "inline constexpr std::array<std::uint16_t, noFlushLutSize> noFlushLut", noFlushLut);
  WriteFormattedArray(output, "inline constexpr std::array<std::uint16_t, flushTableSize> flushLut", flushLut);

  output << "}\n";
  output.flush();
  if (!output.good()) {
    std::cerr << "Failed while writing output file: " << argv[1] << '\n';
    return 1;
  }

  const std::size_t totalBytes =
      (offsets.size() * sizeof(std::uint16_t)) + (noFlushLut.size() * sizeof(std::uint16_t)) + (flushLut.size() * sizeof(std::uint16_t));
  std::cout << std::format("Generated EvaluatorLutHashTables.hpp: offsets={} noFlush={} maxOffset={} flush={} totalBytes={}\n",
                           offsets.size(), noFlushLut.size(), maxOffset, flushLut.size(), totalBytes);
  return 0;
}
