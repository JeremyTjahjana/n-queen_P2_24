#include "nqueens.h"

#include <cstddef>
#include <cstdint>

namespace {

using Mask = std::uint32_t;
using Solutions = std::vector<std::vector<int>>;
constexpr int MAX_N = 12;

// The counting pass keeps only masks. At the final row there is at most one free column.
std::size_t count(Mask board, Mask used, Mask left, Mask right) {
  Mask choices = board & ~(used | left | right);
  if (!choices) return 0;
  if ((used | choices) == board && (choices & (choices - 1)) == 0) return 1;

  std::size_t total = 0;
  while (choices) {
    const Mask bit = choices & -choices;
    choices ^= bit;
    total += count(board, used | bit, (left | bit) << 1, (right | bit) >> 1);
  }
  return total;
}

// Keep vector construction out of the recursive frames so only the leaf materializes its arguments.
[[gnu::noinline]] void writeSolution(Solutions& solutions, int n, std::uint64_t placement, int last) {
  auto& solution = solutions.emplace_back(n);
  solution.back() = last;
  for (int i = n - 2; i >= 0; --i) {
    solution[i] = static_cast<int>(placement & 0xf);
    placement >>= 4;
  }
}

void emit(Mask board, Mask used, Mask left, Mask right, int n, int row,
          std::uint64_t placement, Solutions& solutions) {
  Mask choices = board & ~(used | left | right);
  if (row == n - 1) {
    if (choices) writeSolution(solutions, n, placement, __builtin_ctz(choices));
    return;
  }

  while (choices) {
    const Mask bit = choices & -choices;
    choices ^= bit;
    // Every column fits in one nibble, including on the largest supported board.
    const auto next = (placement << 4) | static_cast<unsigned>(__builtin_ctz(bit));
    emit(board, used | bit, (left | bit) << 1, (right | bit) >> 1, n, row + 1, next, solutions);
  }
}

}  // namespace

std::vector<std::vector<int>> solveNQueens(int n) {
  if (n < 4 || n > MAX_N) return {};

  const Mask board = (Mask{1} << n) - 1;
  const Mask center = Mask{1} << (n / 2);
  std::size_t half = 0;
  for (Mask roots = center - 1; roots;) {
    const Mask bit = roots & -roots;
    roots ^= bit;
    half += count(board, bit, bit << 1, bit >> 1);
  }

  std::size_t size = 2 * half;
  if (n % 2 != 0) size += count(board, center, center << 1, center >> 1);
  Solutions solutions;
  if (size == 0) return solutions;

  // Exact capacity and direct emission avoid both vector growth and an intermediate solution buffer.
  solutions.reserve(size);
  emit(board, 0, 0, 0, n, 0, 0, solutions);
  return solutions;
}
