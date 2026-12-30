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

constexpr int N_deck_size = poker::constants::N_deck_size;
constexpr int N_community_card_count = poker::constants::N_hand_card_count - 2;
constexpr int N_max_showdown_players = 9;
constexpr std::size_t N_sample_hand_count = std::size_t{1} << 16;
constexpr std::size_t N_sample_index_mask = N_sample_hand_count - 1;
constexpr std::size_t N_showdown_table_count = std::size_t{1} << 12;
constexpr std::size_t N_showdown_index_mask = N_showdown_table_count - 1;
constexpr std::int64_t N_all_seven_card_combinations = 133784560;
constexpr std::int64_t N_flop_runout_combinations = 1081;
constexpr std::uint32_t N_rng_seed = 0x504F4B52u;

using DeckArray = std::array<poker::Card, N_deck_size>;
using Hand7 = std::array<poker::Card, poker::constants::N_hand_card_count>;
using CommunityCards = std::array<poker::Card, N_community_card_count>;
using HoleCards = std::pair<poker::Card, poker::Card>;

struct ShowdownTable {
  CommunityCards communityCards{};
  std::array<HoleCards, N_max_showdown_players> playerHands{};
};

struct BenchmarkDatasets {
  DeckArray fullDeck{};
  std::vector<Hand7> flushHands;
  std::vector<Hand7> nonFlushHands;
  std::vector<Hand7> mixedFlushHands;
  std::vector<Hand7> randomHands;
  std::vector<ShowdownTable> showdownTables;
  CommunityCards fixedFlopBaseHand{};
  std::array<poker::Card, N_deck_size - N_community_card_count> remainingFlopDeck{};
};

DeckArray MakeFullDeck() { return poker::Card::AllCards(); }

bool HasFlush(const Hand7 &hand) {
  constexpr auto hasAtLeastFive = [](const std::uint8_t count) { return count >= 5; };
  std::array<std::uint8_t, poker::constants::N_suit_count> suitCounts{};
  for (const poker::Card &card : hand) {
    const int suitIndex = static_cast<int>(card.suit) - 1;
    ++suitCounts[suitIndex];
  }
  return std::ranges::any_of(suitCounts, hasAtLeastFive);
}

Hand7 DealRandomHand(DeckArray &deck, std::mt19937 &rng) {
  Hand7 hand{};
  for (int cardIndex = 0; cardIndex < poker::constants::N_hand_card_count; ++cardIndex) {
    std::uniform_int_distribution<int> distribution(cardIndex, N_deck_size - 1);
    const int swapIndex = distribution(rng);
    std::swap(deck[cardIndex], deck[swapIndex]);
    hand[cardIndex] = deck[cardIndex];
  }
  return hand;
}

std::vector<Hand7> GenerateRandomHands(const std::uint32_t seed) {
  std::mt19937 rng(seed);
  DeckArray deck = MakeFullDeck();
  std::vector<Hand7> hands;
  hands.reserve(N_sample_hand_count);
  for (std::size_t handIndex = 0; handIndex < N_sample_hand_count; ++handIndex) {
    hands.push_back(DealRandomHand(deck, rng));
  }
  return hands;
}

std::vector<Hand7> GenerateNonFlushHands(const std::uint32_t seed) {
  std::mt19937 rng(seed);
  DeckArray deck = MakeFullDeck();
  std::vector<Hand7> hands;
  hands.reserve(N_sample_hand_count);
  while (hands.size() < N_sample_hand_count) {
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
  std::uniform_int_distribution<int> suitDist(0, poker::constants::N_suit_count - 1);

  std::array<std::array<poker::Card, poker::constants::N_rank_count>, poker::constants::N_suit_count> cardsBySuit{};
  std::array<std::array<poker::Card, N_deck_size - poker::constants::N_rank_count>, poker::constants::N_suit_count> offsuitPools{};
  for (int suitIndex = 0; suitIndex < poker::constants::N_suit_count; ++suitIndex) {
    int offsuitCursor = 0;
    for (int candidateSuitIndex = 0; candidateSuitIndex < poker::constants::N_suit_count; ++candidateSuitIndex) {
      const auto suit = static_cast<poker::Suit>(candidateSuitIndex + 1);
      for (int rankIndex = 0; rankIndex < poker::constants::N_rank_count; ++rankIndex) {
        const poker::Card card{suit, static_cast<poker::Rank>(rankIndex + 1)};
        if (candidateSuitIndex == suitIndex) {
          cardsBySuit[suitIndex][rankIndex] = card;
        } else {
          offsuitPools[suitIndex][offsuitCursor++] = card;
        }
      }
    }
  }

  std::vector<Hand7> hands;
  hands.reserve(N_sample_hand_count);
  for (std::size_t handIndex = 0; handIndex < N_sample_hand_count; ++handIndex) {
    const int suitedCount = 5 + suitedCountDist(rng);
    const int flushSuitIndex = suitDist(rng);
    auto &suitedPool = cardsBySuit[flushSuitIndex];
    auto &offsuitPool = offsuitPools[flushSuitIndex];

    Hand7 hand{};
    for (int cardIndex = 0; cardIndex < suitedCount; ++cardIndex) {
      std::uniform_int_distribution<int> pickDist(cardIndex, poker::constants::N_rank_count - 1);
      const int swapIndex = pickDist(rng);
      std::swap(suitedPool[cardIndex], suitedPool[swapIndex]);
      hand[cardIndex] = suitedPool[cardIndex];
    }

    const int offsuitCount = poker::constants::N_hand_card_count - suitedCount;
    for (int cardIndex = 0; cardIndex < offsuitCount; ++cardIndex) {
      std::uniform_int_distribution<int> pickDist(cardIndex, static_cast<int>(offsuitPool.size()) - 1);
      const int swapIndex = pickDist(rng);
      std::swap(offsuitPool[cardIndex], offsuitPool[swapIndex]);
      hand[suitedCount + cardIndex] = offsuitPool[cardIndex];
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
  hands.reserve(N_sample_hand_count);
  for (std::size_t handIndex = 0; handIndex < N_sample_hand_count; ++handIndex) {
    hands.push_back(pickFlushDist(rng) ? flushHands[handIndex] : nonFlushHands[handIndex]);
  }
  return hands;
}

std::vector<ShowdownTable> GenerateShowdownTables(const std::uint32_t seed) {
  std::mt19937 rng(seed);
  DeckArray deck = MakeFullDeck();
  constexpr int N_cards_per_table = N_community_card_count + N_max_showdown_players * 2;
  std::vector<ShowdownTable> tables;
  tables.reserve(N_showdown_table_count);

  for (std::size_t tableIndex = 0; tableIndex < N_showdown_table_count; ++tableIndex) {
    for (int cardIndex = 0; cardIndex < N_cards_per_table; ++cardIndex) {
      std::uniform_int_distribution<int> distribution(cardIndex, N_deck_size - 1);
      const int swapIndex = distribution(rng);
      std::swap(deck[cardIndex], deck[swapIndex]);
    }

    ShowdownTable table{};
    for (int boardIndex = 0; boardIndex < N_community_card_count; ++boardIndex) {
      table.communityCards[boardIndex] = deck[boardIndex];
    }
    for (int playerIndex = 0; playerIndex < N_max_showdown_players; ++playerIndex) {
      const int holeOffset = N_community_card_count + playerIndex * 2;
      table.playerHands[playerIndex] = HoleCards{deck[holeOffset], deck[holeOffset + 1]};
    }
    tables.push_back(table);
  }
  return tables;
}

std::array<poker::Card, N_deck_size - N_community_card_count> BuildRemainingFlopDeck(const DeckArray &fullDeck,
                                                                                     const CommunityCards &fixedFlopBaseHand) {
  const auto isInBaseHand = [&fixedFlopBaseHand](const poker::Card &candidate) {
    return std::ranges::any_of(
        fixedFlopBaseHand, [&candidate](const poker::Card &baseCard) { return baseCard.suit == candidate.suit && baseCard.rank == candidate.rank; });
  };

  std::array<poker::Card, N_deck_size - N_community_card_count> remainingDeck{};
  int remainingIndex = 0;
  for (const poker::Card &card : fullDeck) {
    if (!isInBaseHand(card)) {
      remainingDeck[remainingIndex++] = card;
    }
  }
  return remainingDeck;
}

const BenchmarkDatasets &GetDatasets() {
  static const BenchmarkDatasets datasets = []() {
    BenchmarkDatasets built{};
    built.fullDeck = MakeFullDeck();
    built.flushHands = GenerateFlushHands(N_rng_seed + 1u);
    built.nonFlushHands = GenerateNonFlushHands(N_rng_seed + 2u);
    built.mixedFlushHands = GenerateMixedFlushHands(built.flushHands, built.nonFlushHands, N_rng_seed + 3u);
    built.randomHands = GenerateRandomHands(N_rng_seed + 4u);
    built.showdownTables = GenerateShowdownTables(N_rng_seed + 5u);
    built.fixedFlopBaseHand = CommunityCards{
        poker::Card{poker::Suit::Spades, poker::Rank::Ace},    poker::Card{poker::Suit::Spades, poker::Rank::King},
        poker::Card{poker::Suit::Spades, poker::Rank::Queen},  poker::Card{poker::Suit::Hearts, poker::Rank::Jack},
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
    handIndex = (handIndex + 1) & N_sample_index_mask;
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
      const auto playerScore = static_cast<std::uint32_t>(EvaluatorType::Evaluate(table.playerHands[playerIndex], communitySpan));
      winningScore = std::max(winningScore, playerScore);
    }
    benchmark::DoNotOptimize(winningScore);
    // Power-of-two mask avoids modulo overhead inside the hot loop.
    tableIndex = (tableIndex + 1) & N_showdown_index_mask;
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
      hand[5] = datasets.remainingFlopDeck[turnIndex];
      for (int riverIndex = turnIndex + 1; riverIndex < remainingCount; ++riverIndex) {
        hand[6] = datasets.remainingFlopDeck[riverIndex];
        scoreChecksum += static_cast<std::uint64_t>(EvaluatorType::Evaluate(handSpan));
      }
    }
    benchmark::DoNotOptimize(scoreChecksum);
  }
  state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * N_flop_runout_combinations);
}

template <poker::types::Evaluator EvaluatorType> void BenchmarkAllSevenCardCombinations(benchmark::State &state) {
  const auto &deck = GetDatasets().fullDeck;
  Hand7 hand{deck[0], deck[1], deck[2], deck[3], deck[4], deck[5], deck[6]};
  const std::span<const poker::Card> handSpan{hand};

  auto warmupScore = EvaluatorType::Evaluate(handSpan);
  benchmark::DoNotOptimize(warmupScore);

  for ([[maybe_unused]] const auto iteration : state) {
    std::uint64_t scoreChecksum = 0;
    for (int firstCard = 0; firstCard <= N_deck_size - 7; ++firstCard) {
      hand[0] = deck[firstCard];
      for (int secondCard = firstCard + 1; secondCard <= N_deck_size - 6; ++secondCard) {
        hand[1] = deck[secondCard];
        for (int thirdCard = secondCard + 1; thirdCard <= N_deck_size - 5; ++thirdCard) {
          hand[2] = deck[thirdCard];
          for (int fourthCard = thirdCard + 1; fourthCard <= N_deck_size - 4; ++fourthCard) {
            hand[3] = deck[fourthCard];
            for (int fifthCard = fourthCard + 1; fifthCard <= N_deck_size - 3; ++fifthCard) {
              hand[4] = deck[fifthCard];
              for (int sixthCard = fifthCard + 1; sixthCard <= N_deck_size - 2; ++sixthCard) {
                hand[5] = deck[sixthCard];
                for (int seventhCard = sixthCard + 1; seventhCard <= N_deck_size - 1; ++seventhCard) {
                  hand[6] = deck[seventhCard];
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
  state.SetItemsProcessed(static_cast<std::int64_t>(state.iterations()) * N_all_seven_card_combinations);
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

} // namespace
