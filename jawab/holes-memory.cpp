#include "nqueens.h"

#include <cstdint>

namespace {

using Mask = std::uint32_t;
using Solutions = std::vector<std::vector<int>>;
constexpr int MAX_N = 12;

std::size_t count(const std::uint16_t* rows, int remaining, Mask used, Mask left, Mask right) {
  Mask choices = *rows & ~(used | left | right);
  if (remaining == 1) return choices != 0;
  std::size_t total = 0;
  while (choices) {
    const Mask bit = choices & -choices;
    choices ^= bit;
    total += count(rows + 1, remaining - 1, used | bit, (left | bit) << 1, (right | bit) >> 1);
  }
  return total;
}

[[gnu::noinline]] void store(Solutions& out, int n, std::uint64_t path, int last) {
  auto& row = out.emplace_back(n);
  row[n - 1] = last;
  for (int r = n - 2; r >= 0; --r) {
    row[r] = path & 15;
    path >>= 4;
  }
}

void emit(const std::uint16_t* rows, int remaining, Mask used, Mask left, Mask right,
          std::uint64_t path, int n, Solutions& out) {
  Mask choices = *rows & ~(used | left | right);
  if (remaining == 1) {
    if (choices) store(out, n, path, __builtin_ctz(choices));
    return;
  }
  while (choices) {
    const Mask bit = choices & -choices;
    choices ^= bit;
    emit(rows + 1, remaining - 1, used | bit, (left | bit) << 1, (right | bit) >> 1,
         (path << 4) | __builtin_ctz(bit), n, out);
  }
}

}  // namespace

std::vector<std::vector<int>> solveHoles(int n, const std::vector<std::string>& grid) {
  if (n < 4 || n > MAX_N) return {};
  std::uint16_t rows[MAX_N];
  Mask covered = 0;
  for (int r = 0; r < n; ++r) {
    Mask allowed = 0;
    for (int c = 0; c < n; ++c) allowed |= Mask(grid[r][c] != 'H') << c;
    if (!allowed) return {};
    rows[r] = allowed;
    covered |= allowed;
  }
  if (covered != (Mask{1} << n) - 1) return {};

  // Count before allocating so the outer vector never grows or writes spare slots.
  const std::size_t size = count(rows, n, 0, 0, 0);
  if (!size) return {};
  Solutions out;
  out.reserve(size);
  emit(rows, n, 0, 0, 0, 0, n, out);
  return out;
}
