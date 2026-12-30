#include <benchmark/benchmark.h>

#include "Card.hpp"
#include "Constants.hpp"
#include "Evaluator/EvaluatorDpHash.hpp"
#include "Evaluator/EvaluatorLutHash.hpp"
#include "Types.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <random>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace {

constexpr int deckSize = poker::constants::deckSize;
constexpr int communityCardCount = poker::constants::communityCardCount;
constexpr int maxShowdownPlayers = 9;
constexpr std::size_t sampleHandCount = std::size_t{1} << 16;
constexpr std::size_t sampleIndexMask = sampleHandCount - 1;
constexpr std::size_t showdownTableCount = std::size_t{1} << 12;
constexpr std::size_t showdownIndexMask = showdownTableCount - 1;
constexpr std::int64_t allSevenCardCombinations = 133784560;
constexpr std::int64_t flopRunoutCombinations = 1081;
constexpr std::uint32_t rngSeed = 0x504F4B52u;

using DeckArray = std::array<poker::Card, deckSize>;
using Hand7 = std::array<poker::Card, poker::constants::handCardCount>;
using CommunityCards = std::array<poker::Card, communityCardCount>;
using HoleCards = std::pair<poker::Card, poker::Card>;

struct ShowdownTable {
  CommunityCards communityCards{};
  std::array<HoleCards, maxShowdownPlayers> playerHands{};
};

struct BenchmarkDatasets {
  DeckArray fullDeck{};
  std::vector<Hand7> flushHands;
  std::vector<Hand7> nonFlushHands;
  std::vector<Hand7> mixedFlushHands;
  std::vector<Hand7> randomHands;
  std::vector<ShowdownTable> showdownTables;
  CommunityCards fixedFlopBaseHand{};
  std::array<poker::Card, deckSize - communityCardCount> remainingFlopDeck{};
};

DeckArray MakeFullDeck() { return poker::Card::AllCards(); }

bool HasFlush(const Hand7 &hand) {
  constexpr auto hasAtLeastFive = [](const std::uint8_t count) { return count >= 5; };
  std::array<std::uint8_t, poker::constants::suitCount> suitCounts{};
  for (const poker::Card &card : hand) {
    const int suitIndex = static_cast<int>(card.suit) - 1;
    ++suitCounts[static_cast<std::size_t>(suitIndex)];
  }
  return std::ranges::any_of(suitCounts, hasAtLeastFive);
}

Hand7 DealRandomHand(DeckArray &deck, std::mt19937 &rng) {
  Hand7 hand{};
  for (const int cardIndex : std::views::iota(0, poker::constants::handCardCount)) {
    std::uniform_int_distribution<int> distribution(cardIndex, deckSize - 1);
    const int swapIndex = distribution(rng);
    std::swap(deck[static_cast<std::size_t>(cardIndex)], deck[static_cast<std::size_t>(swapIndex)]);
    hand[static_cast<std::size_t>(cardIndex)] = deck[static_cast<std::size_t>(cardIndex)];
  }
  return hand;
}

std::vector<Hand7> GenerateRandomHands(const std::uint32_t seed) {
  std::mt19937 rng(seed);
  DeckArray deck = MakeFullDeck();
  std::vector<Hand7> hands;
  hands.reserve(sampleHandCount);
  for ([[maybe_unused]] const std::size_t handIndex : std::views::iota(std::size_t{0}, sampleHandCount)) {
    hands.push_back(DealRandomHand(deck, rng));
  }
  return hands;
}

std::vector<Hand7> GenerateNonFlushHands(const std::uint32_t seed) {
  std::mt19937 rng(seed);
  DeckArray deck = MakeFullDeck();
  std::vector<Hand7> hands;
  hands.reserve(sampleHandCount);
  while (hands.size() < sampleHandCount) {
    const Hand7 candidate = DealRandomHand(deck, rng);
    if (!HasFlush(candidate)) {
      hands.push_back(candidate);
    }
  }
  return hands;
}

std::vector<Hand7> GenerateFlushHands(const std::uint32_t seed) {
  std::mt19937 rng(seed);
  // Combinatorial counts C(13,k) * C(39,7-k) for 5-, 6-, and 7-suited hands.
  std::discrete_distribution<int> suitedCountDist({953757.0, 66924.0, 1716.0});
  std::uniform_int_distribution<int> suitDist(0, poker::constants::suitCount - 1);

  std::array<std::array<poker::Card, poker::constants::rankCount>, poker::constants::suitCount> cardsBySuit{};
  std::array<std::array<poker::Card, deckSize - poker::constants::rankCount>, poker::constants::suitCount> offsuitPools{};
  for (const int suitIndex : std::views::iota(0, poker::constants::suitCount)) {
    int offsuitCursor = 0;
    for (const int candidateSuitIndex : std::views::iota(0, poker::constants::suitCount)) {
      const auto suit = static_cast<poker::Suit>(candidateSuitIndex + 1);
      for (const int rankIndex : std::views::iota(0, poker::constants::rankCount)) {
        const poker::Card card{suit, static_cast<poker::Rank>(rankIndex + 1)};
        if (candidateSuitIndex == suitIndex) {
          cardsBySuit[static_cast<std::size_t>(suitIndex)][static_cast<std::size_t>(rankIndex)] = card;
        } else {
          offsuitPools[static_cast<std::size_t>(suitIndex)][static_cast<std::size_t>(offsuitCursor++)] = card;
        }
      }
    }
  }

  std::vector<Hand7> hands;
  hands.reserve(sampleHandCount);
  for ([[maybe_unused]] const std::size_t handIndex : std::views::iota(std::size_t{0}, sampleHandCount)) {
    const int suitedCount = 5 + suitedCountDist(rng);
    const int flushSuitIndex = suitDist(rng);
    auto &suitedPool = cardsBySuit[static_cast<std::size_t>(flushSuitIndex)];
    auto &offsuitPool = offsuitPools[static_cast<std::size_t>(flushSuitIndex)];

    Hand7 hand{};
    for (const int cardIndex : std::views::iota(0, suitedCount)) {
      std::uniform_int_distribution<int> pickDist(cardIndex, poker::constants::rankCount - 1);
      const int swapIndex = pickDist(rng);
      std::swap(suitedPool[static_cast<std::size_t>(cardIndex)], suitedPool[static_cast<std::size_t>(swapIndex)]);
      hand[static_cast<std::size_t>(cardIndex)] = suitedPool[static_cast<std::size_t>(cardIndex)];
    }

    const int offsuitCount = poker::constants::handCardCount - suitedCount;
    for (const int cardIndex : std::views::iota(0, offsuitCount)) {
      std::uniform_int_distribution<int> pickDist(cardIndex, static_cast<int>(offsuitPool.size()) - 1);
      const int swapIndex = pickDist(rng);
      std::swap(offsuitPool[static_cast<std::size_t>(cardIndex)], offsuitPool[static_cast<std::size_t>(swapIndex)]);
      hand[static_cast<std::size_t>(suitedCount + cardIndex)] = offsuitPool[static_cast<std::size_t>(cardIndex)];
    }

    std::ranges::shuffle(hand, rng);
    hands.push_back(hand);
  }
  return hands;
}

std::vector<Hand7> GenerateMixedFlushHands(const std::vector<Hand7> &flushHands, const std::vector<Hand7> &nonFlushHands, const std::uint32_t seed) {
  std::mt19937 rng(seed);
  std::bernoulli_distribution pickFlushDist(0.5);
  std::vector<Hand7> hands;
  hands.reserve(sampleHandCount);
  for (const std::size_t handIndex : std::views::iota(std::size_t{0}, sampleHandCount)) {
    hands.push_back(pickFlushDist(rng) ? flushHands[handIndex] : nonFlushHands[handIndex]);
  }
  return hands;
}

std::vector<ShowdownTable> GenerateShowdownTables(const std::uint32_t seed) {
  std::mt19937 rng(seed);
  DeckArray deck = MakeFullDeck();
  constexpr int cardsPerTable = communityCardCount + maxShowdownPlayers * 2;
  std::vector<ShowdownTable> tables;
  tables.reserve(showdownTableCount);

  for ([[maybe_unused]] const std::size_t tableIndex : std::views::iota(std::size_t{0}, showdownTableCount)) {
    for (const int cardIndex : std::views::iota(0, cardsPerTable)) {
      std::uniform_int_distribution<int> distribution(cardIndex, deckSize - 1);
      const int swapIndex = distribution(rng);
      std::swap(deck[static_cast<std::size_t>(cardIndex)], deck[static_cast<std::size_t>(swapIndex)]);
    }

    ShowdownTable table{};
    std::ranges::copy(std::span<const poker::Card>{deck.data(), communityCardCount}, table.communityCards.begin());
    for (const int playerIndex : std::views::iota(0, maxShowdownPlayers)) {
      const auto holeOffset = static_cast<std::size_t>(communityCardCount + playerIndex * 2);
      table.playerHands[static_cast<std::size_t>(playerIndex)] = HoleCards{deck[holeOffset], deck[holeOffset + 1]};
    }
    tables.push_back(table);
  }
  return tables;
}

std::array<poker::Card, deckSize - communityCardCount> BuildRemainingFlopDeck(const DeckArray &fullDeck,
                                                                               const CommunityCards &fixedFlopBaseHand) {
  const auto isNotInBaseHand = [&fixedFlopBaseHand](const poker::Card &candidate) {
    return std::ranges::none_of(fixedFlopBaseHand, [&candidate](const poker::Card &baseCard) { return baseCard == candidate; });
  };

  std::array<poker::Card, deckSize - communityCardCount> remainingDeck{};
  std::ranges::copy_if(fullDeck, remainingDeck.begin(), isNotInBaseHand);
  return remainingDeck;
}

const BenchmarkDatasets &GetDatasets() {
  static const BenchmarkDatasets datasets = [] {
    BenchmarkDatasets built{};
    built.fullDeck = MakeFullDeck();
    built.flushHands = GenerateFlushHands(rngSeed + 1u);
    built.nonFlushHands = GenerateNonFlushHands(rngSeed + 2u);
    built.mixedFlushHands = GenerateMixedFlushHands(built.flushHands, built.nonFlushHands, rngSeed + 3u);
    built.randomHands = GenerateRandomHands(rngSeed + 4u);
    built.showdownTables = GenerateShowdownTables(rngSeed + 5u);
    built.fixedFlopBaseHand = CommunityCards{
        poker::Card{poker::Suit::Spades, poker::Rank::Ace},   poker::Card{poker::Suit::Spades, poker::Rank::King},
        poker::Card{poker::Suit::Spades, poker::Rank::Queen}, poker::Card{poker::Suit::Hearts, poker::Rank::Jack},
        poker::Card{poker::Suit::Diamond, poker::Rank::Seven},
    };
    built.remainingFlopDeck = BuildRemainingFlopDeck(built.fullDeck, built.fixedFlopBaseHand);
    return built;
  }();
  return datasets;
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkHandPool(benchmark::State &state, const std::vector<Hand7> &hands) {
  auto warmupScore = EvaluatorType::Evaluate(std::span<const poker::Card>{hands[0]});
  benchmark::DoNotOptimize(warmupScore);

  std::size_t handIndex = 0;
  for ([[maybe_unused]] const auto iteration : state) {
    auto score = EvaluatorType::Evaluate(std::span<const poker::Card>{hands[handIndex]});
    benchmark::DoNotOptimize(score);
    // Power-of-two mask avoids modulo overhead inside the hot loop.
    handIndex = (handIndex + 1) & sampleIndexMask;
  }
  state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()));
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkFlush(benchmark::State &state) {
  BenchmarkHandPool<EvaluatorType>(state, GetDatasets().flushHands);
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkNonFlush(benchmark::State &state) {
  BenchmarkHandPool<EvaluatorType>(state, GetDatasets().nonFlushHands);
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkFlushBranchMispredict(benchmark::State &state) {
  BenchmarkHandPool<EvaluatorType>(state, GetDatasets().mixedFlushHands);
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkRandomHands(benchmark::State &state) {
  BenchmarkHandPool<EvaluatorType>(state, GetDatasets().randomHands);
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkGameplayShowdown(benchmark::State &state) {
  const int playerCount = static_cast<int>(state.range(0));
  const auto &tables = GetDatasets().showdownTables;
  const std::span<const poker::Card> warmupCommunity{tables[0].communityCards};
  auto warmupScore = EvaluatorType::Evaluate(tables[0].playerHands[0], warmupCommunity);
  benchmark::DoNotOptimize(warmupScore);

  std::size_t tableIndex = 0;
  for ([[maybe_unused]] const auto iteration : state) {
    const ShowdownTable &table = tables[tableIndex];
    const std::span<const poker::Card> communitySpan{table.communityCards};
    std::uint32_t winningScore = 0;
    for (int playerIndex = 0; playerIndex < playerCount; ++playerIndex) {
      const auto playerScore = static_cast<std::uint32_t>(EvaluatorType::Evaluate(table.playerHands[static_cast<std::size_t>(playerIndex)], communitySpan));
      winningScore = std::max(winningScore, playerScore);
    }
    benchmark::DoNotOptimize(winningScore);
    // Power-of-two mask avoids modulo overhead inside the hot loop.
    tableIndex = (tableIndex + 1) & showdownIndexMask;
  }
  state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * playerCount);
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkFlopEquityRollout(benchmark::State &state) {
  const auto &datasets = GetDatasets();
  Hand7 hand{};
  std::ranges::copy(datasets.fixedFlopBaseHand, hand.begin());
  hand[5] = datasets.remainingFlopDeck[0];
  hand[6] = datasets.remainingFlopDeck[1];
  const std::span<const poker::Card> handSpan{hand};

  auto warmupScore = EvaluatorType::Evaluate(handSpan);
  benchmark::DoNotOptimize(warmupScore);

  const int remainingCount = static_cast<int>(datasets.remainingFlopDeck.size());
  for ([[maybe_unused]] const auto iteration : state) {
    std::uint64_t scoreChecksum = 0;
    for (int turnIndex = 0; turnIndex < remainingCount - 1; ++turnIndex) {
      hand[5] = datasets.remainingFlopDeck[static_cast<std::size_t>(turnIndex)];
      for (int riverIndex = turnIndex + 1; riverIndex < remainingCount; ++riverIndex) {
        hand[6] = datasets.remainingFlopDeck[static_cast<std::size_t>(riverIndex)];
        scoreChecksum += static_cast<std::uint64_t>(EvaluatorType::Evaluate(handSpan));
      }
    }
    benchmark::DoNotOptimize(scoreChecksum);
  }
  state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * flopRunoutCombinations);
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkAllSevenCardCombinations(benchmark::State &state) {
  const auto &deck = GetDatasets().fullDeck;
  Hand7 hand{deck[0], deck[1], deck[2], deck[3], deck[4], deck[5], deck[6]};
  const std::span<const poker::Card> handSpan{hand};

  auto warmupScore = EvaluatorType::Evaluate(handSpan);
  benchmark::DoNotOptimize(warmupScore);

  for ([[maybe_unused]] const auto iteration : state) {
    std::uint64_t scoreChecksum = 0;
    for (int firstCard = 0; firstCard <= deckSize - 7; ++firstCard) {
      hand[0] = deck[static_cast<std::size_t>(firstCard)];
      for (int secondCard = firstCard + 1; secondCard <= deckSize - 6; ++secondCard) {
        hand[1] = deck[static_cast<std::size_t>(secondCard)];
        for (int thirdCard = secondCard + 1; thirdCard <= deckSize - 5; ++thirdCard) {
          hand[2] = deck[static_cast<std::size_t>(thirdCard)];
          for (int fourthCard = thirdCard + 1; fourthCard <= deckSize - 4; ++fourthCard) {
            hand[3] = deck[static_cast<std::size_t>(fourthCard)];
            for (int fifthCard = fourthCard + 1; fifthCard <= deckSize - 3; ++fifthCard) {
              hand[4] = deck[static_cast<std::size_t>(fifthCard)];
              for (int sixthCard = fifthCard + 1; sixthCard <= deckSize - 2; ++sixthCard) {
                hand[5] = deck[static_cast<std::size_t>(sixthCard)];
                for (int seventhCard = sixthCard + 1; seventhCard <= deckSize - 1; ++seventhCard) {
                  hand[6] = deck[static_cast<std::size_t>(seventhCard)];
                  scoreChecksum += static_cast<std::uint64_t>(EvaluatorType::Evaluate(handSpan));
                }
              }
            }
          }
        }
      }
    }
    benchmark::DoNotOptimize(scoreChecksum);
  }
  state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * allSevenCardCombinations);
}

template <poker::types::Evaluator EvaluatorType> class EvaluatorBenchmarkRegistrar {
public:
  explicit EvaluatorBenchmarkRegistrar(const std::string_view evaluatorName) {
    benchmark::RegisterBenchmark(std::format("{}/Flush", evaluatorName), &BenchmarkFlush<EvaluatorType>)->Unit(benchmark::kNanosecond);
    benchmark::RegisterBenchmark(std::format("{}/NonFlush", evaluatorName), &BenchmarkNonFlush<EvaluatorType>)->Unit(benchmark::kNanosecond);
    benchmark::RegisterBenchmark(std::format("{}/FlushBranchMispredict", evaluatorName), &BenchmarkFlushBranchMispredict<EvaluatorType>)
        ->Unit(benchmark::kNanosecond);
    benchmark::RegisterBenchmark(std::format("{}/RandomHands", evaluatorName), &BenchmarkRandomHands<EvaluatorType>)->Unit(benchmark::kNanosecond);
    benchmark::RegisterBenchmark(std::format("{}/GameplayShowdown", evaluatorName), &BenchmarkGameplayShowdown<EvaluatorType>)
        ->Arg(2)
        ->Arg(6)
        ->Arg(9)
        ->Unit(benchmark::kNanosecond);
    benchmark::RegisterBenchmark(std::format("{}/FlopEquityRollout", evaluatorName), &BenchmarkFlopEquityRollout<EvaluatorType>)
        ->Unit(benchmark::kMicrosecond);
    benchmark::RegisterBenchmark(std::format("{}/AllSevenCardCombinations", evaluatorName), &BenchmarkAllSevenCardCombinations<EvaluatorType>)
        ->Unit(benchmark::kMillisecond);
  }
};

const EvaluatorBenchmarkRegistrar<poker::evaluator::dp_hash::EvaluatorDpHash> dpHashBenchmarks{"EvaluatorDpHash"};
const EvaluatorBenchmarkRegistrar<poker::evaluator::lut_hash::EvaluatorLutHash> lutHashBenchmarks{"EvaluatorLutHash"};

}
