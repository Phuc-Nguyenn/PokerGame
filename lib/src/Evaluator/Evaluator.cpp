#include "Evaluator/Evaluator.hpp"
#include "contract.hpp"

#include <algorithm>
#include <bit>
#include <tracy/Tracy.hpp>

namespace poker::evaluator {

namespace {

void GenNoFlushTable(int pos, int left, std::array<std::uint8_t, N_rank_count> &q,
                     std::array<std::uint32_t, N_no_flush_table_size> &noFlushTable) {
  PRECOND(pos >= 0 && pos <= N_rank_count, std::format("pos=[{}] max_pos=[{}]", pos, N_rank_count));
  PRECOND(left >= 0 && left <= N_hand_card_count, std::format("left=[{}] max_left=[{}]", left, N_hand_card_count));

  if (pos == N_rank_count) {
    if (left != 0)
      return;

    std::array<int, N_hand_card_count> r{};
    int n = 0;
    for (int rk = 0; rk < N_rank_count; ++rk)
      for (int c = 0; c < q[rk]; ++c)
        r[n++] = rk;

    ASSERT(n == N_hand_card_count, std::format("n=[{}] expected=[{}]", n, N_hand_card_count));

    const int hash = HashNQuinaryK(q.data(), N_rank_count, N_hand_card_count);
    ASSERT(hash >= 0 && hash < N_no_flush_table_size, std::format("hash=[{}] table_size=[{}]", hash, N_no_flush_table_size));
    noFlushTable[hash] = BestOf7NoFlush(r);
    return;
  }

  // 
  const int maxCount = std::min(N_suit_count, left);
  for (int c = 0; c <= maxCount; ++c) {
    q[pos] = static_cast<std::uint8_t>(c);
    GenNoFlushTable(pos + 1, left - c, q, noFlushTable);
  }
  q[pos] = 0;
}

void BuildFlushTable(std::array<std::uint32_t, N_flush_table_size> &flushTable) {
  ZoneScoped;
  for (std::uint32_t mask = 0; mask < N_flush_table_size; ++mask) {
    if (std::popcount(mask) < 5)
      continue;

    int sf = -1;
    for (int top = N_rank_count - 1; top >= 4; --top) {
      if (((mask >> (top - 4)) & 31u) == 31u) {
        sf = top;
        break;
      }
    }
    if (sf < 0 && (mask & 0x100Fu) == 0x100Fu)
      sf = 3; // wheel (A-2-3-4-5)

    if (sf >= 0) {
      flushTable[mask] = (static_cast<std::uint32_t>(HandCategory::StraightFlush) << 20) | (static_cast<std::uint32_t>(sf) << 16);
      continue;
    }

    std::uint32_t s = static_cast<std::uint32_t>(HandCategory::Flush) << 20;
    int shift = 16;
    int taken = 0;
    for (int rk = N_rank_count - 1; rk >= 0 && taken < 5; --rk) {
      if (mask & (1u << rk)) {
        s |= static_cast<std::uint32_t>(rk) << shift;
        shift -= 4;
        ++taken;
      }
    }
    ASSERT(taken == 5, std::format("taken=[{}] mask=[{}]", taken, mask));
    flushTable[mask] = s;
  }
}

} // namespace

std::uint32_t Eval5NoFlush(std::span<const int, 5> r) {
  ZoneScoped;
  std::array<int, N_rank_count> cnt{};
  for (int i = 0; i < 5; ++i) {
    PRECOND(r[i] >= 0 && r[i] < N_rank_count, r[i]);
    cnt[r[i]]++;
    PRECOND(cnt[r[i]] <= N_suit_count, cnt[r[i]]);
  }

  std::array<int, 5> ord{}; // ordered ranks by how often they appear and then the rank, i.e. most meaningful/powerful rank first
  int n = 0; // distinct ranks, by (count desc, rank desc)
  for (int c = 4; c >= 1; --c)
    for (int rk = N_rank_count - 1; rk >= 0; --rk)
      if (cnt[rk] == c)
        ord[n++] = rk;

  ASSERT(n >= 2 && n <= 5, "at least 2 distinct ranks when there are 5 cards");

  HandCategory cat{};
  if (cnt[ord[0]] == 4)
    cat = HandCategory::Quads;
  else if (cnt[ord[0]] == 3 && cnt[ord[1]] == 2)
    cat = HandCategory::FullHouse;
  else if (cnt[ord[0]] == 3)
    cat = HandCategory::Trips;
  else if (cnt[ord[0]] == 2 && cnt[ord[1]] == 2)
    cat = HandCategory::TwoPair;
  else if (cnt[ord[0]] == 2)
    cat = HandCategory::Pair;
  else {
    const bool wheel = (n == 5 && ord[0] == 12 && ord[1] == 3); // A-2-3-4-5 case where idx(5) = 3 so we check 12-3-2-1-0
    if (n == 5 && (ord[0] - ord[4] == 4 || wheel)) {
      const std::uint32_t straightScore =
          (static_cast<std::uint32_t>(HandCategory::Straight) << 20) | ((wheel ? 3u : static_cast<std::uint32_t>(ord[0])) << 16);
      POSTCOND(GetCategory(straightScore) == HandCategory::Straight, straightScore);
      return straightScore;
    }
    cat = HandCategory::HighCard;
  }

  std::uint32_t s = static_cast<std::uint32_t>(cat) << 20;
  for (int i = 0; i < n; ++i)
    s |= static_cast<std::uint32_t>(ord[i]) << (16 - 4 * i);

  POSTCOND(GetCategory(s) == cat, s);
  return s;
}

std::uint32_t BestOf7NoFlush(std::span<const int, N_hand_card_count> r) {
  ZoneScoped;
  std::uint32_t best = 0;
  for (int a = 0; a < N_hand_card_count; ++a) {
    for (int b = a + 1; b < N_hand_card_count; ++b) {
      std::array<int, 5> h{};
      int n = 0;
      for (int i = 0; i < N_hand_card_count; ++i) {
        if (i != a && i != b)
          h[n++] = r[i];
      }
      ASSERT(n == 5, n);
      best = std::max(best, Eval5NoFlush(h));
    }
  }
  POSTCOND(GetCategory(best) <= HandCategory::Quads, best);
  return best;
}

Evaluator::Tables::Tables() {
  ZoneScoped;
  std::array<std::uint8_t, N_rank_count> q{};
  {
    ZoneScopedN("GenNoFlushTable");
    GenNoFlushTable(0, N_hand_card_count, q, noFlush);
  }
  BuildFlushTable(flush);
}

const Evaluator::Tables &Evaluator::GetTables() {
  ZoneScoped;
  static const Tables tables;
  return tables;
}

Evaluator::Evaluator() { (void)GetTables(); }

std::uint32_t Evaluator::Evaluate(std::span<const Card> cards) {
  ZoneScoped;
  PRECOND(cards.size() == N_hand_card_count, std::format("cards_size=[{}] expected=[{}]", cards.size(), N_hand_card_count));

  const auto &tables = GetTables();
  std::array<std::uint8_t, N_rank_count> q{};
  std::array<std::uint16_t, N_suit_count> suitMask{};

  for (const Card &card : cards) {
    const int rk = RankToIndex(card.rank);
    const int st = SuitToIndex(card.suit);
    PRECOND((suitMask[st] & (1u << rk)) == 0, std::format("rank=[{}] suit=[{}]", static_cast<int>(card.rank), static_cast<int>(card.suit)));

    ++q[rk];
    ASSERT(q[rk] <= N_suit_count, std::format("rank_idx=[{}] count=[{}]", rk, q[rk]));
    suitMask[st] |= static_cast<std::uint16_t>(1u << rk);
  }

  for (int st = 0; st < N_suit_count; ++st) {
    if (std::popcount(suitMask[st]) >= 5) {
      ASSERT(suitMask[st] < N_flush_table_size, std::format("suit_mask=[{}] table_size=[{}]", suitMask[st], N_flush_table_size));
      const std::uint32_t score = tables.flush[suitMask[st]];
      POSTCOND(GetCategory(score) == HandCategory::Flush || GetCategory(score) == HandCategory::StraightFlush,
               std::format("score=[{}] category=[{}]", score, static_cast<int>(GetCategory(score))));
      return score;
    }
  }

  const int hash = HashNQuinaryK(q.data(), N_rank_count, N_hand_card_count);
  ASSERT(hash >= 0 && hash < N_no_flush_table_size, std::format("hash=[{}] table_size=[{}]", hash, N_no_flush_table_size));
  const std::uint32_t score = tables.noFlush[hash];
  POSTCOND(GetCategory(score) <= HandCategory::Quads, std::format("score=[{}] category=[{}]", score, static_cast<int>(GetCategory(score))));
  return score;
}

std::uint32_t Evaluator::Evaluate(const std::pair<Card, Card> &holeCards, std::span<const Card> communityCards) {
  ZoneScoped;
  PRECOND(communityCards.size() == N_hand_card_count - 2,
          std::format("community_cards_size=[{}] expected=[{}]", communityCards.size(), N_hand_card_count - 2));
  const std::array<Card, N_hand_card_count> hand{
      holeCards.first,   holeCards.second,  communityCards[0], communityCards[1],
      communityCards[2], communityCards[3], communityCards[4],
  };
  return Evaluate(hand);
}

} // namespace poker::evaluator
