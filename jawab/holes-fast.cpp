#include "nqueens.h"

#include <algorithm>
#include <cstdint>

namespace {

using Mask = std::uint32_t;
using Lanes = std::uint64_t;

enum class Mode { direct, mirror, orbit, filteredOrbit };

template <int n>
struct Search {
  static constexpr Mask board = (Mask{1} << n) - 1;
  Mask allowed[n];
  std::uint8_t viableAt[n][n];
  int columns[n];
  Lanes attacks[n];
  Mask attackFifth[n];
  std::vector<std::vector<int>> solutions;

  // Each bit is a dihedral image that may still avoid all holes. A hole
  // clears that image at its inverse-transformed square in the search board.
  void initViable() {
    constexpr int e = n - 1;
    for (auto& row : viableAt) {
      for (auto& fit : row) fit = 0xff;
    }
    for (int r = 0; r < n; ++r) {
      for (Mask holes = board ^ allowed[r]; holes; holes &= holes - 1) {
        const int c = __builtin_ctz(holes);
        viableAt[r][c] &= ~1u;
        viableAt[r][e - c] &= ~2u;
        viableAt[e - r][c] &= ~4u;
        viableAt[e - r][e - c] &= ~8u;
        viableAt[c][r] &= ~16u;
        viableAt[e - c][r] &= ~32u;
        viableAt[c][e - r] &= ~64u;
        viableAt[e - c][e - r] &= ~128u;
      }
    }
  }

  void initAttacks() {
    for (int c = 0; c < n; ++c) {
      const Mask bit = Mask{1} << c;
      Lanes lanes = 0;
      for (int d = 1; d <= 4; ++d) {
        lanes |= Lanes((bit | (bit << d) | (bit >> d)) & board) << (16 * (d - 1));
      }
      attacks[c] = lanes;
      attackFifth[c] = (bit | (bit << 5) | (bit >> 5)) & board;
    }
  }

  template <bool checkHoles>
  void emitOrbit(unsigned fit) {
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
    for (int i = 0; i < size; ++i) {
      const int* placement = orbit[order[i]];
      if constexpr (checkHoles) {
        if (!(fit & (1u << order[i]))) continue;
      }
      solutions.emplace_back(placement, placement + n);
    }
  }

  // Fold across the vertical axis only when the input board has that symmetry.
  template <Mode mode>
  void emit(unsigned fit) {
    if constexpr (mode == Mode::orbit || mode == Mode::filteredOrbit) {
      emitOrbit<mode == Mode::filteredOrbit>(fit);
    } else {
      solutions.emplace_back(columns, columns + n);
      if constexpr (mode == Mode::mirror) {
        int mirror[n];
        for (int r = 0; r < n; ++r) mirror[r] = n - 1 - columns[r];
        solutions.emplace_back(mirror, mirror + n);
      }
    }
  }

  template <int count>
  static bool anyEmpty(Lanes masks) {
    // At most 12 bits are used in each 16-bit lane. An empty lane borrows on subtraction.
    constexpr Lanes flags = 0x8000800080008000ULL >> (16 * (4 - count));
    constexpr Lanes ones = 0x0001000100010001ULL >> (16 * (4 - count));
    return ((masks - ones) & flags) != 0;
  }

  template <int row, Mode mode>
  void finish(Mask free, Lanes near, Lanes far, unsigned fit) {
    constexpr int remaining = n - row;
    if constexpr (remaining == 1) {
      if (near) {
        columns[row] = __builtin_ctzll(near);
        if constexpr (mode == Mode::filteredOrbit) fit &= viableAt[row][columns[row]];
        if (fit) emit<mode>(fit);
      }
    } else {
      if (anyEmpty<remaining >= 4 ? 4 : remaining>(near)) return;
      if constexpr (remaining > 4) {
        if (anyEmpty<remaining - 4>(far)) return;
      }
      if constexpr (remaining >= 4) {
        // Every unused column has to appear in at least one remaining row.
        Lanes cover = near | far;
        cover |= cover >> 32;
        cover |= cover >> 16;
        if ((cover & 0xffff) != free) return;
      }
      for (Mask bits = near & 0xffff; bits; bits &= bits - 1) {
        const Mask bit = bits & -bits;
        const int c = __builtin_ctz(bit);
        columns[row] = c;
        unsigned nextFit = fit;
        if constexpr (mode == Mode::filteredOrbit) {
          nextFit &= viableAt[row][c];
          if (!nextFit) continue;
        }
        const Lanes next = (near >> 16) | (far << 48);
        if constexpr (remaining == 6) {
          finish<row + 1, mode>(free ^ bit, next & ~attacks[c], (far >> 16) & ~Lanes(attackFifth[c]), nextFit);
        } else {
          finish<row + 1, mode>(free ^ bit, next & ~attacks[c], 0, nextFit);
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

  template <int row, Mode mode>
  void visit(Mask used, Mask left, Mask right, unsigned fit = 255) {
    if constexpr (n - row <= 6) {
      const Mask free = board & ~used;
      Lanes near = 0, far = 0;
      masks<row, 0>(free, left, right, near, far);
      finish<row, mode>(free, near, far, fit);
    } else {
      Mask bits = allowed[row] & ~(used | left | right);
      while (bits) {
        const Mask bit = bits & -bits;
        bits ^= bit;
        columns[row] = __builtin_ctz(bit);
        unsigned nextFit = fit;
        if constexpr (mode == Mode::filteredOrbit) {
          nextFit &= viableAt[row][columns[row]];
          if (!nextFit) continue;
        }
        visit<row + 1, mode>(used | bit, (left | bit) << 1, (right | bit) >> 1, nextFit);
      }
    }
  }

  template <Mode mode>
  void startOrbit() {
    // D4 edge pruning reference: Calvinismee/n-queen_P2_7, normal-v3.cpp (dd86ae4).
    // Orient the board so the queen nearest a corner on any edge is on the top edge at the left.
    columns[0] = 0;
    for (int second = 2; second < n; ++second) {
      // For a queen in the top-left corner, comparing with the transpose orders the two adjacent edges.
      for (int row = 2; row < n; ++row) allowed[row] = row < second ? board & ~Mask{2} : board;
      const Mask bit = Mask{1} << second;
      columns[1] = second;
      unsigned fit = 255;
      if constexpr (mode == Mode::filteredOrbit) fit = viableAt[0][0] & viableAt[1][second];
      if (fit) visit<2, mode>(Mask{1} | bit, (Mask{2} | bit) << 1, bit >> 1, fit);
    }

    const Mask withoutEdges = board & ~(Mask{1} | (Mask{1} << (n - 1)));
    for (int first = 1; first <= (n - 2) / 2; ++first) {
      columns[0] = first;
      for (int row = 1; row < n - 1; ++row)
        allowed[row] = (row < first || row >= n - first) ? withoutEdges : board;
      allowed[n - 1] = (board >> (2 * first)) << first;
      const Mask bit = Mask{1} << first;
      unsigned fit = 255;
      if constexpr (mode == Mode::filteredOrbit) fit = viableAt[0][first];
      if (fit) visit<1, mode>(bit, bit << 1, bit >> 1, fit);
    }
  }

  void start() {
    const Mask half = (Mask{1} << (n / 2)) - 1;
    bool symmetric = true;
    for (int r = 0; r < n && symmetric; ++r) {
      Mask reverse = 0;
      for (int c = 0; c < n; ++c) reverse |= ((allowed[r] >> c) & 1u) << (n - 1 - c);
      symmetric = reverse == allowed[r];
    }
    if (!symmetric) {
      visit<0, Mode::direct>(0, 0, 0);
      return;
    }
    for (Mask roots = allowed[0] & half; roots; roots &= roots - 1) {
      const Mask bit = roots & -roots;
      columns[0] = __builtin_ctz(bit);
      visit<1, Mode::mirror>(bit, bit << 1, bit >> 1);
    }
    if constexpr (n % 2 != 0) {
      const Mask center = half + 1;
      if (allowed[0] & center) {
        columns[0] = n / 2;
        // If row zero is fixed by reflection, row one breaks the tie.
        for (Mask roots = allowed[1] & half & ~((center << 1) | (center >> 1)); roots; roots &= roots - 1) {
          const Mask bit = roots & -roots;
          columns[1] = __builtin_ctz(bit);
          visit<2, Mode::mirror>(center | bit, ((center << 1) | bit) << 1, ((center >> 1) | bit) >> 1);
        }
      }
    }
  }
};

template <int n>
std::vector<std::vector<int>> solve(const std::vector<std::string>& grid) {
  Search<n> search;
  Mask unionOfColumns = 0;
  int holes = 0;
  for (int r = 0; r < n; ++r) {
    Mask row = 0;
    for (int c = 0; c < n; ++c) row |= Mask(grid[r][c] != 'H') << c;
    if (!row) return {};
    search.allowed[r] = row;
    unionOfColumns |= row;
    holes += n - __builtin_popcount(row);
  }
  if (unionOfColumns != Search<n>::board) return {};

  if constexpr (n >= 9) search.solutions.reserve(Mask{1} << (n + (n >= 11 ? 2 : 0)));
  search.initAttacks();
  // For sparse holes, track viable images of each partial placement.
  // Stop searching a branch as soon as all eight images hit a hole.
  // This does not assume the holes themselves are symmetric. Dense boards are
  // faster when holes instead prune partial placements inside the search.
  constexpr int sparseLimit = 16;
  if (holes <= sparseLimit) {
    if (!holes) {
      search.template startOrbit<Mode::orbit>();
    } else {
      search.initViable();
      search.template startOrbit<Mode::filteredOrbit>();
    }
    return std::move(search.solutions);
  }

  // Put the more constrained end first; reversing rows preserves all attacks.
  const auto weight = [&](int r) { return __builtin_popcount(search.allowed[r]); };
  const bool reverse = weight(n - 1) * weight(n - 2) * weight(n - 3) < weight(0) * weight(1) * weight(2);
  if (reverse) for (int r = 0; r < n / 2; ++r) std::swap(search.allowed[r], search.allowed[n - 1 - r]);
  search.start();
  if (reverse) {
    for (auto& solution : search.solutions) {
      for (int r = 0; r < n / 2; ++r) std::swap(solution[r], solution[n - 1 - r]);
    }
  }
  return std::move(search.solutions);
}

}  // namespace

std::vector<std::vector<int>> solveHoles(int n, const std::vector<std::string>& grid) {
  switch (n) {
    case 4: return solve<4>(grid);
    case 5: return solve<5>(grid);
    case 6: return solve<6>(grid);
    case 7: return solve<7>(grid);
    case 8: return solve<8>(grid);
    case 9: return solve<9>(grid);
    case 10: return solve<10>(grid);
    case 11: return solve<11>(grid);
    case 12: return solve<12>(grid);
    default: return {};
  }
}
