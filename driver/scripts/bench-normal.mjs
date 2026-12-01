// Usage: node driver/scripts/bench-normal.mjs [solver module directory ...]
// ROUNDS=0 verifies exact solution sets without running the benchmark.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { resolve } from "node:path";
import { pathToFileURL } from "node:url";

const counts = [2, 10, 4, 40, 92, 352, 724, 2680, 14200];
const tests = counts.map((count, index) => {
  const n = index + 4;
  const board = (1 << n) - 1;
  const expected = [];
  // Independent bitmask search with no symmetry or lookahead.
  function enumerate(cols, left, right, key) {
    if (cols === board) {
      expected.push(key);
      return;
    }
    for (let bits = board & ~(cols | left | right); bits; bits &= bits - 1) {
      const bit = bits & -bits;
      enumerate(cols | bit, (left | bit) << 1, (right | bit) >>> 1, key * 16 + 31 - Math.clz32(bit));
    }
  }
  enumerate(0, 0, 0, 0);
  assert.equal(expected.length, count);
  return { n, expected: expected.sort((a, b) => a - b) };
});

const paths = process.argv.slice(2);
if (paths.length === 0) paths.push("Solver/dist/kelompok24/normal-fast");
const variants = await Promise.all(paths.map(async (path) => ({
  path,
  create: (await import(pathToFileURL(resolve(path, "solver.mjs")))).default,
  wasmBinary: readFileSync(resolve(path, "solver.wasm")),
  times: tests.map(() => []),
})));

async function run(variant, n, expected) {
  const mod = await variant.create({ wasmBinary: variant.wasmBinary });
  const input = mod._nq_alloc_input(3 + n * n);
  mod.HEAPU8[input] = n;
  mod.HEAPU8.fill(46, input + 3, input + 3 + n * n);
  assert.equal(mod._nq_prepare(0, 0), 0);
  const start = performance.now();
  const result = mod._nq_solve();
  const ms = performance.now() - start;
  assert.equal(result, 0);
  if (expected) {
    assert.equal(mod._nq_pack(), n * expected.length);
    assert.equal(mod._nq_count(), expected.length);
    const actual = [];
    const data = mod.HEAPU8;
    const offset = mod._nq_result();
    for (let i = offset; i < offset + n * expected.length; i += n) {
      let key = 0;
      for (let j = 0; j < n; ++j) {
        assert(data[i + j] < n);
        key = key * 16 + data[i + j];
      }
      actual.push(key);
    }
    assert.deepEqual(actual.sort((a, b) => a - b), expected, `${variant.path}, N=${n}`);
  }
  return ms;
}

for (const variant of variants) {
  for (const { n, expected } of tests) await run(variant, n, expected);
  console.log(`Verified exact, duplicate-free solution sets for N=4–12: ${variant.path}`);
}

const rounds = Number(process.env.ROUNDS ?? 16);
assert(Number.isInteger(rounds) && rounds >= 0, "ROUNDS must be a nonnegative integer");
if (rounds > 0) {
  for (let r = 0; r < rounds; ++r) {
    for (const [i, { n }] of tests.entries()) {
      for (let k = 0; k < variants.length; ++k) {
        const v = variants[(r + k) % variants.length];
        await run(v, n); // One untimed warmup; all eight runs use fresh modules.
        let best = Infinity;
        for (let j = 0; j < 7; ++j) best = Math.min(best, await run(v, n));
        v.times[i].push(best);
      }
    }
  }
  const median = (values) => {
    const sorted = values.toSorted((a, b) => a - b);
    return (sorted[(sorted.length - 1) >> 1] + sorted[sorted.length >> 1]) / 2;
  };
  console.log(`Median of batch minima (µs), ${rounds} batches of seven, N=4–12:`);
  for (const v of variants) {
    const perCase = v.times.map(median);
    const total = perCase.reduce((sum, ms) => sum + ms, 0);
    console.log(v.path, ...perCase.map((ms) => (ms * 1000).toFixed(2)), "total", (total * 1000).toFixed(2));
  }
}
