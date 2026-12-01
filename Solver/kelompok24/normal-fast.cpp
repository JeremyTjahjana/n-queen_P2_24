#include "nqueens.h"

#include <algorithm>
#include <cstdint>

namespace {

using Mask = std::uint32_t;
constexpr int MAX_N = 12;

struct Search {
  int n;
  Mask board;
  Mask allowed[MAX_N];
  int columns[MAX_N];
  std::vector<std::vector<int>> solutions;

  void emitOrbit() {
    int orbit[8][MAX_N];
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
    for (int i = 0; i < 8; ++i) {
      bool duplicate = false;
      if (tied) {
        for (int j = 0; j < i && !duplicate; ++j)
          duplicate = orbit[i][0] == orbit[j][0] && std::equal(orbit[i] + 1, orbit[i] + n, orbit[j] + 1);
      }
      if (!duplicate) solutions.emplace_back(orbit[i], orbit[i] + n);
    }
  }

  static Mask attacks(Mask bit, int distance) {
    return bit | (bit << distance) | (bit >> distance);
  }

  void finishFour(int row, Mask free, Mask first, Mask second, Mask third, Mask fourth) {
    // Each unused column must appear in at least one of the remaining candidate masks.
    if (!first || !second || !third || !fourth || (first | second | third | fourth) != free) return;
    while (first) {
      const Mask a = first & -first;
      first ^= a;
      Mask next = second & ~attacks(a, 1);
      const Mask lastTwo = third & ~attacks(a, 2);
      const Mask lastOne = fourth & ~attacks(a, 3);
      if (!lastTwo || !lastOne || (next | lastTwo | lastOne) != (free ^ a)) continue;
      while (next) {
        const Mask b = next & -next;
        next ^= b;
        Mask tail = lastTwo & ~attacks(b, 1);
        const Mask end = lastOne & ~attacks(b, 2);
        if (!end) continue;
        while (tail) {
          const Mask c = tail & -tail;
          tail ^= c;
          const Mask d = end & ~attacks(c, 1);
          if (!d) continue;
          columns[row] = __builtin_ctz(a);
          columns[row + 1] = __builtin_ctz(b);
          columns[row + 2] = __builtin_ctz(c);
          columns[row + 3] = __builtin_ctz(d);
          emitOrbit();
        }
      }
    }
  }

  Mask safe(int row, Mask free, Mask left, Mask right, int distance) const {
    return free & allowed[row + distance] & ~((left << distance) | (right >> distance));
  }

  void visit(int row, Mask used, Mask left, Mask right) {
    if (row == n - 5 || row == n - 4) {
      const Mask free = board & ~used;
      Mask first = safe(row, free, left, right, 0);
      const Mask second = safe(row, free, left, right, 1);
      const Mask third = safe(row, free, left, right, 2);
      const Mask fourth = safe(row, free, left, right, 3);
      if (row == n - 4) {
        finishFour(row, free, first, second, third, fourth);
        return;
      }

      const Mask fifth = safe(row, free, left, right, 4);
      if (!second || !third || !fourth || !fifth || (first | second | third | fourth | fifth) != free) return;
      while (first) {
        const Mask bit = first & -first;
        first ^= bit;
        columns[row] = __builtin_ctz(bit);
        finishFour(row + 1, free ^ bit, second & ~attacks(bit, 1), third & ~attacks(bit, 2),
                   fourth & ~attacks(bit, 3), fifth & ~attacks(bit, 4));
      }
      return;
    }
    if (row == n) {
      emitOrbit();
      return;
    }

    Mask candidates = allowed[row] & ~(used | left | right);
    while (candidates) {
      const Mask bit = candidates & -candidates;
      candidates ^= bit;
      columns[row] = __builtin_ctz(bit);
      visit(row + 1, used | bit, (left | bit) << 1, (right | bit) >> 1);
    }
  }

  void visitFrom(Mask bit) {
    visit(1, bit, bit << 1, bit >> 1);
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
      visit(2, Mask{1} | bit, (Mask{2} | bit) << 1, bit >> 1);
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

}  // namespace

std::vector<std::vector<int>> solveNQueens(int n) {
  if (n < 4 || n > MAX_N) return {};

  Search search{n, (Mask{1} << n) - 1, {}, {}, {}};
  if (n >= 10) search.solutions.reserve(Mask{1} << (n + 2));
  search.run();
  return std::move(search.solutions);
}
