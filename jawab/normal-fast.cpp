#include "nqueens.h"

#include <algorithm>
#include <cstdint>

namespace {

using Mask = std::uint32_t;

// Specialize by size and row so the hot search uses fixed offsets and shifts.
template <int n>
struct Search {
  static constexpr Mask board = (Mask{1} << n) - 1;
  Mask allowed[n];
  int columns[n];
  std::vector<std::vector<int>> solutions;

  void emitOrbit() {
    int orbit[8][n];
    const int end = n - 1;
    for (int row = 0; row < n; ++row) {
      const int col = columns[row];
      orbit[0][row] = col;
      orbit[1][row] = end - col;
      orbit[2][end - row] = col;
      orbit[3][end - row] = end - col;
      orbit[4][col] = row;
      orbit[5][col] = end - row;
      orbit[6][end - col] = row;
      orbit[7][end - col] = end - row;
    }

    // The corner DFS already chooses between a board and its transpose.
    // The other branches fix the minimum first column, leaving only ties to compare.
    bool tied = false;
    for (int i = 1; columns[0] != 0 && i < 8; ++i) {
      if (orbit[i][0] != columns[0]) continue;
      tied = true;
      if (std::lexicographical_compare(orbit[i] + 1, orbit[i] + n, columns + 1, columns + n)) return;
    }
    // No reflection can fix a nonattacking placement. A quarter-turn has
    // two distinct images, a half-turn four, and a generic orbit eight.
    int size = 8;
    if (tied && std::equal(orbit[0], orbit[0] + n, orbit[3])) {
      size = std::equal(orbit[0], orbit[0] + n, orbit[5]) ? 2 : 4;
    }
    const int order[8] = {0, 1, 4, 5, 2, 3, 6, 7};
    for (int i = 0; i < size; ++i) solutions.emplace_back(orbit[order[i]], orbit[order[i]] + n);
  }

  static Mask attacks(Mask bit, int distance) {
    return bit | (bit << distance) | (bit >> distance);
  }

  // Four row masks per word: 16 bits per row and at most 12 in use.
  using Lanes = std::uint64_t;
  Lanes attackNear[n], attackFar[n];

  void initAttacks() {
    for (int c = 0; c < n; ++c) {
      const Mask bit = Mask{1} << c;
      Lanes near = 0;
      for (int i = 0; i < 4; ++i) {
        near |= Lanes(attacks(bit, i + 1) & board) << (16 * i);
      }
      attackNear[c] = near;
      // With at most six live rows, only one lane remains in far after a move.
      attackFar[c] = attacks(bit, 5) & board;
    }
  }

  template <int count>
  static bool anyEmpty(Lanes x) {
    // Subtract one per live lane: an empty lane sets an otherwise unused high bit.
    constexpr Lanes marks = 0x8000800080008000ULL >> ((4 - count) * 16);
    constexpr Lanes ones = 0x0001000100010001ULL >> ((4 - count) * 16);
    return ((x - ones) & marks) != 0;
  }

  template <int row>
  void finish(Mask free, Lanes near, Lanes far) {
    constexpr int remaining = n - row;
    if constexpr (remaining == 1) {
      if (near) {
        columns[row] = __builtin_ctzll(near);
        emitOrbit();
      }
    } else {
      if (anyEmpty<remaining >= 4 ? 4 : remaining>(near)) return;
      if constexpr (remaining > 4) {
        if (anyEmpty<remaining - 4>(far)) return;
      }
      if constexpr (remaining >= 4) {
        // Every unused column needs a candidate in at least one remaining row.
        Lanes covered = near | far;
        covered |= covered >> 32;
        covered |= covered >> 16;
        if (Mask(covered & 0xffff) != free) return;
      }
      for (Mask bits = near & 0xffff; bits; bits &= bits - 1) {
        const int col = __builtin_ctz(bits);
        columns[row] = col;
        if constexpr (remaining > 4) {
          const Lanes after = ((near >> 16) | (far << 48)) & ~attackNear[col];
          finish<row + 1>(free ^ (Mask{1} << col), after, (far >> 16) & ~attackFar[col]);
        } else {
          finish<row + 1>(free ^ (Mask{1} << col), (near >> 16) & ~attackNear[col], 0);
        }
      }
    }
  }

  template <int row, int offset>
  void masks(Mask free, Mask left, Mask right, Lanes& near, Lanes& far) const {
    const Lanes possible = free & allowed[row + offset] & ~((left << offset) | (right >> offset));
    if constexpr (offset < 4) near |= possible << (16 * offset);
    else far |= possible << (16 * (offset - 4));
    if constexpr (row + offset + 1 < n) masks<row, offset + 1>(free, left, right, near, far);
  }

  template <int row>
  void visit(Mask used, Mask left, Mask right) {
    if constexpr (n - row <= 6) {
      const Mask free = board & ~used;
      Lanes near = 0, far = 0;
      masks<row, 0>(free, left, right, near, far);
      finish<row>(free, near, far);
    } else {
      Mask candidates = allowed[row] & ~(used | left | right);
      while (candidates) {
        const Mask bit = candidates & -candidates;
        candidates ^= bit;
        columns[row] = __builtin_ctz(bit);
        visit<row + 1>(used | bit, (left | bit) << 1, (right | bit) >> 1);
      }
    }
  }

  void visitFrom(Mask bit) {
    visit<1>(bit, bit << 1, bit >> 1);
  }

  void run() {
    // D4 edge pruning reference: Calvinismee/n-queen_P2_7, normal-v3.cpp (dd86ae4).
    // Orient the board so the queen nearest a corner on any edge is on the top edge at the left.
    columns[0] = 0;
    for (int second = 2; second < n; ++second) {
      // For a queen in the top-left corner, comparing with the transpose orders the two adjacent edges.
      for (int row = 2; row < n; ++row) allowed[row] = row < second ? board & ~Mask{2} : board;
      const Mask bit = Mask{1} << second;
      columns[1] = second;
      visit<2>(Mask{1} | bit, (Mask{2} | bit) << 1, bit >> 1);
    }

    const Mask withoutEdges = board & ~(Mask{1} | (Mask{1} << (n - 1)));
    for (int first = 1; first <= (n - 2) / 2; ++first) {
      columns[0] = first;
      for (int row = 1; row < n - 1; ++row)
        allowed[row] = (row < first || row >= n - first) ? withoutEdges : board;
      allowed[n - 1] = (board >> (2 * first)) << first;
      visitFrom(Mask{1} << first);
    }
  }
};

template <int n>
std::vector<std::vector<int>> solve() {
  Search<n> search{};
  // Extra output capacity avoids intermediate vector growth.
  if constexpr (n >= 7) search.solutions.reserve(Mask{1} << (n + (n >= 11 ? 2 : 0)));
  search.initAttacks();
  search.run();
  return std::move(search.solutions);
}

}  // namespace

std::vector<std::vector<int>> solveNQueens(int n) {
  switch (n) {
    case 4: return solve<4>();
    case 5: return solve<5>();
    case 6: return solve<6>();
    case 7: return solve<7>();
    case 8: return solve<8>();
    case 9: return solve<9>();
    case 10: return solve<10>();
    case 11: return solve<11>();
    case 12: return solve<12>();
    default: return {};
  }
}
