"""Exercise the actual SDK patch with synthetic packets, without a GPU or game files."""
import os
from pathlib import Path
import subprocess
import tempfile


HARNESS = r"""
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <immintrin.h>
#include <random>
#include <span>
#include <vector>

#define REX_ARCH_AMD64 1
#define SCOPE_profile_cpu_f(...)
namespace rex {
uint32_t byte_swap(uint32_t value) { return std::byteswap(value); }
}
#include "constants.inc"

using Pair = std::pair<uint32_t, uint32_t>;
constexpr uint32_t kBufferSize = 4096;
bool Merge(const Pair* ranges, size_t count, std::vector<Pair>& out) {
#include "merge.inc"
  out.assign(merged_ranges.begin(), merged_ranges.end());
  return true;
}

int main() {
  std::mt19937 rng(5457496);
  // Compare integer bits, including signed zeros and distinct NaN payloads.
  std::array<uint32_t, 2056> src{}, dst{};
  for (unsigned trial = 0; trial < 12000; ++trial) {
    unsigned n = trial % 2049, from = rng() % 4, to = rng() % 4;
    for (auto& x : src) x = rng();
    src[from] = std::byteswap(trial % 2 ? 0x7fc00001u : 0x80000000u);
    dst.fill(0xdeadbeef);
    for (unsigned i = 0; i < n; ++i) dst[to + i] = std::byteswap(src[from + i]);
    auto expected = dst;
    if (n && trial % 3 == 0) dst[to] ^= trial % 2 ? 1u : 0x80000000u;
    if (n && trial % 3 == 1) dst[to + n - 1] ^= 0x80000000u;
    bool changed = CopyShaderConstants(dst.data() + to, src.data() + from, n);
    if (changed != (n && trial % 3 != 2) || dst != expected) {
      std::fprintf(stderr, "constant packet %u failed\n", trial);
      return 1;
    }
  }

  // Model the union one byte at a time, independent of sorting and merging.
  for (unsigned trial = 0; trial < 10000; ++trial) {
    std::vector<Pair> input(trial % 2 ? 1 : rng() % 12), out;
    std::array<bool, kBufferSize> expected{};
    bool valid = true;
    for (auto& [start, length] : input) {
      start = trial % 17 ? rng() % kBufferSize : UINT32_MAX;
      length = trial % 7 ? rng() % 512 : 0;
      if (!length) continue;
      if (uint64_t(start) + length > kBufferSize) valid = false;
      else std::fill_n(expected.begin() + start, length, true);
    }
    if (Merge(input.data(), input.size(), out) != valid) return 2;
    if (!valid) continue;
    uint32_t previous = 0;
    for (auto [start, length] : out) {
      if (!length || uint64_t(start) + length > kBufferSize ||
          (previous && start <= previous)) return 3;
      previous = start + length;
      while (length--) {
        if (!expected[start]) return 4;
        expected[start++] = false;
      }
    }
    if (std::find(expected.begin(), expected.end(), true) != expected.end()) return 5;
  }
  std::puts("12000 shader packets and 10000 memory range sets passed");
}
"""


def main():
    if not os.getenv("AFRO_PATCHED_SDK"):
        print("skip: set AFRO_PATCHED_SDK to test GPU batches")
        return
    graphics = Path(os.environ["AFRO_PATCHED_SDK"]) / "src/graphics"
    cp = (graphics / "d3d12/command_processor.cpp").read_text(encoding="utf-8")
    sm = (graphics / "shared_memory.cpp").read_text(encoding="utf-8")
    start = cp.index("static bool CopyShaderConstants(")
    constants = cp[start:cp.index("\n}", start) + 2]
    start = sm.index("{", sm.index("bool SharedMemory::RequestRanges(")) + 1
    end = sm.index("  for (const std::pair<uint32_t, uint32_t>& range : merged_ranges)", start)
    with tempfile.TemporaryDirectory() as work:
        tmp = Path(work)
        (tmp / "constants.inc").write_text(constants, encoding="utf-8")
        (tmp / "merge.inc").write_text(sm[start:end], encoding="utf-8")
        (tmp / "test.cpp").write_text(HARNESS, encoding="utf-8")
        exe = tmp / "test.exe"
        subprocess.run([os.environ.get("CXX", "clang++"), "-std=c++23", "-msse4.1", "-O2",
                        "test.cpp", "-o", exe], cwd=tmp, check=True)
        subprocess.run([exe], cwd=tmp, check=True)


if __name__ == "__main__":
    main()
