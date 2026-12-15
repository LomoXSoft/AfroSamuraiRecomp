// Uses the local Europe build's headers, but synthetic data and stub callbacks.
// Compile this translation unit alone and link the SDK runtime (see README).
#include "../app/src/mesh_bounds.cpp"

#include <cstdio>

#if !AFRO_REGION_USA
#include <array>
#include <bit>
#include <cstdlib>
#include <random>
#include <vector>

namespace {
constexpr uint32_t query = 0x1000, root = 0x2000, filter = 0x3000, table = 0x4000;
constexpr uint32_t vertices = 0x5004, sp = 0xf000;
alignas(64) uint8_t arena[65536];
std::vector<uint16_t> visited;
unsigned fallback = 0;

void Check(bool ok) {
  if (!ok) std::abort();
}

void Callback(PPCContext& ctx, uint8_t* base) {
  Check(ctx.r3.u32 == query && ctx.r4.u32 == ctx.r1.u32 + 80);
  const uint16_t mat = ctx.r5.u16;
  visited.push_back(mat);
  for (unsigned j = 0; j < 3; ++j) {
    Check(std::memcmp(base + ctx.r4.u32 + j * 16, base + vertices + (mat * 3 + j) * 20, 16) == 0);
  }
  ctx.r3.u64 = mat % 3 != 0;
}
}  // namespace

REX_EXTERN(sub_82397AE8) { Callback(ctx, base); }
REX_EXTERN(sub_82673818) { Callback(ctx, base); }
REX_EXTERN(__imp__sub_82397C78) { ++fallback; }
REX_EXTERN(__imp__sub_8264DB98) { ++fallback; }

int main() {
  auto* base = arena;
  PPCContext ctx{};
  ctx.fpscr.InitHost();
  std::mt19937 random(17);
  std::array<uint32_t, 2> leaves{root + 0x100, root + 0x200};
  REX_STORE_U32(root + 32, leaves[0]);
  REX_STORE_U32(root + 36, leaves[1]);
  REX_STORE_U32(filter, table);
  for (uint32_t addr : {root, leaves[0], leaves[1], query + 80}) {
    for (unsigned axis = 0; axis < 3; ++axis) {
      REX_STORE_U32(addr + axis * 4, std::bit_cast<uint32_t>(-1.f));
      REX_STORE_U32(addr + axis * 4 + 16, std::bit_cast<uint32_t>(1.f));
    }
  }
  for (unsigned trial = 0; trial < 4000; ++trial) {
    const bool include = trial % 4 != 0;
    const bool no_filter = trial % 4 == 1;
    const uint16_t allow = trial % 4 == 2 ? random() & 7 : 0xffff;
    const uint16_t deny = random() & 7;
    REX_STORE_U16(filter + 8, allow);
    REX_STORE_U16(filter + 10, deny);
    std::vector<uint16_t> expected;
    uint16_t last = 0xffff;
    std::memset(base + query + 584, 0xff, 26);
    for (unsigned n = 0; n < 2; ++n) {
      const auto node = leaves[n];
      const bool outside = trial % 7 == n;
      REX_STORE_U32(node, std::bit_cast<uint32_t>(outside ? 2.f : -1.f));
      REX_STORE_U32(node + 16, std::bit_cast<uint32_t>(outside ? 3.f : 1.f));
      REX_STORE_U32(node + 32, UINT32_MAX);
      REX_STORE_U16(node + 38, 8);
      REX_STORE_U32(node + 40, vertices);
      for (unsigned i = 0; i < 8; ++i) {
        const uint16_t mat = 8 * n + i, flags = random() & 7;
        REX_STORE_U16(table + 36 * mat + 34, flags);
        const uint32_t entry = node + 44 + i * 8;
        REX_STORE_U16(entry + 6, mat);
        bool pass = !outside && (no_filter || (allow == 0xffff ? !(flags & deny) : (flags & allow)));
        for (unsigned axis = 0; axis < 3; ++axis) {
          float low = 10, high = -10;
          for (unsigned j = 0; j < 3; ++j) {
            const uint16_t id = mat * 3 + j;
            const auto v = vertices + id * 20;
            REX_STORE_U16(entry + j * 2, id);
            const float f = i == 0 ? 1.f : float(int(random() % 9) - 4);
            low = std::min(low, f);
            high = std::max(high, f);
            REX_STORE_U32(v + axis * 4, std::bit_cast<uint32_t>(f));
            REX_STORE_U32(v + 12, 0x7fc00000 + id);
            REX_STORE_U32(v + 16, id);
          }
          pass &= low <= 1.f && high >= -1.f;
        }
        if (pass) {
          expected.push_back(mat);
          if (mat % 3) last = mat;
        }
      }
    }
    ctx.r1.u64 = sp;
    ctx.lr = 123;
    ctx.r3.u64 = query;
    ctx.r4.u64 = root;
    ctx.r5.u64 = no_filter ? 0 : filter;
    visited.clear();
    (include ? sub_8264DB98 : sub_82397C78)(ctx, base);
    Check(visited == expected && ctx.r1.u64 == sp && ctx.lr == 123);
    Check(ctx.r3.u64 == (last != 0xffff) && REX_LOAD_U16(query + 608) == last);
    for (unsigned j = 0; j < 3; ++j) {
      const auto output = query + 584 + j * 8;
      if (last == 0xffff) Check(REX_LOAD_U64(output) == UINT64_MAX);
      else Check(std::memcmp(base + output, base + vertices + (last * 3 + j) * 20 + 12, 8) == 0);
    }
  }
  Check(!fallback);
  ctx.r4.u64 = 0;
  sub_8264DB98(ctx, base);
  Check(fallback == 1);
  std::puts("4000 mesh queries passed");
}
#else
int main() { std::puts("Skipped mesh checks for USA build"); }
#endif
