// Europe executable only. Override the two weak ReXGlue function aliases.
// The detailed triangle tests and their side effects stay in the guest.
#include "afro_region.h"

#if !AFRO_REGION_USA
#include "generated/default/afrorecomp_pch.h"

#include <rex/cvar.h>
#include <immintrin.h>
#include <cstring>

REX_EXTERN(sub_82397AE8);
REX_EXTERN(sub_82673818);
REX_EXTERN(__imp__sub_82397C78);
REX_EXTERN(__imp__sub_8264DB98);

REXCVAR_DEFINE_BOOL(afro_mesh_bounds, true, "Afro",
                    "Reject disjoint mesh triangles before calling the guest intersection test");

namespace {

// A vertex uses 20 bytes, so consecutive positions aren't 16-byte aligned.
// The guest gathers 16 bytes with two aligned reads. Do the same at the
// physical mapping boundary or address wrap, where host bytes aren't adjacent.
inline __m128i ReadVertex(uint8_t* base, uint32_t addr) {
  if ((addr & 0x1fffffffu) > 0x1ffffff0u) [[unlikely]] {
    const uint32_t split = 16 - (addr & 15);
    __m128i raw;
    std::memcpy(&raw, REX_RAW_ADDR(addr), split);
    std::memcpy(reinterpret_cast<uint8_t*>(&raw) + split, REX_RAW_ADDR(addr + split), 16 - split);
    return raw;
  }
  return _mm_loadu_si128(reinterpret_cast<const __m128i*>(REX_RAW_ADDR(addr)));
}

inline __m128 GuestVector(__m128i raw) {
  return _mm_castsi128_ps(_mm_shuffle_epi8(raw, _mm_set_epi8(
      0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)));
}

struct Bounds {
  __m128 low, high;

  static Bounds Load(uint8_t* base, uint32_t addr) {
    addr &= ~15u;  // lvx
    return {GuestVector(ReadVertex(base, addr)), GuestVector(ReadVertex(base, addr + 16))};
  }

  bool Overlaps(Bounds other) const {
    // VMX x,y,z occupy host lanes 3,2,1. Touching boxes count as hits.
    auto mask = _mm_and_ps(_mm_cmpge_ps(high, other.low), _mm_cmpge_ps(other.high, low));
    return (_mm_movemask_ps(mask) & 14) == 14;
  }
};

// Both walks visit left before right. Keep the pending siblings in the
// original guest frame. There is no host recursion or fixed host stack limit.
template <bool has_include_mask>
void WalkMesh(PPCContext& ctx, uint8_t* base) {
  const uint32_t query = ctx.r3.u32, filter = ctx.r5.u32;
  uint32_t node = ctx.r4.u32;
  const auto saved_sp = ctx.r1.u64;
  const auto saved_lr = ctx.lr;
  const uint32_t frame = ctx.r1.u32 - 528;
  ctx.r1.u32 = frame;
  REX_STORE_U32(frame, uint32_t(saved_sp));
  uint32_t top = frame + 128;
  REX_STORE_U32(top, 0);
  const Bounds bounds = Bounds::Load(base, query + 80);
  uint8_t hit = 0;
  while (node) {
    ctx.fpscr.enableFlushMode();
    if (bounds.Overlaps(Bounds::Load(base, node))) {
      const auto child = REX_LOAD_U32(node + 32);
      if (child != UINT32_MAX) {
        top += 4;
        REX_STORE_U32(top, REX_LOAD_U32(node + 36));
        node = child;
        continue;
      }

      const uint32_t count = REX_LOAD_U16(node + 38);
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t entry = node + 44 + 8 * i;
        const uint16_t material = REX_LOAD_U16(entry + 6);
        if (filter) {
          const uint32_t table = REX_LOAD_U32(filter);
          const uint16_t flags = REX_LOAD_U16(table + 36u * material + 34);
          const uint16_t allow = has_include_mask ? REX_LOAD_U16(filter + 8) : 0xffff;
          if (allow == 0xffff) {
            if (flags & REX_LOAD_U16(filter + 10)) continue;
          } else if (!(flags & allow)) {
            continue;
          }
        }

        const uint32_t vertices = REX_LOAD_U32(node + 40);
        const auto a = ReadVertex(base, vertices + 20u * REX_LOAD_U16(entry));
        const auto b = ReadVertex(base, vertices + 20u * REX_LOAD_U16(entry + 2));
        const auto c = ReadVertex(base, vertices + 20u * REX_LOAD_U16(entry + 4));
        const auto x = GuestVector(a), y = GuestVector(b), z = GuestVector(c);
        // Same operand order and flush mode as the first check in both
        // callees (sub_8218B600). Keep every candidate, in original order.
        ctx.fpscr.enableFlushMode();
        const Bounds triangle{_mm_min_ps(_mm_min_ps(x, y), z), _mm_max_ps(_mm_max_ps(x, y), z)};
        if (!bounds.Overlaps(triangle)) continue;

        auto* out = reinterpret_cast<__m128i*>(REX_RAW_ADDR(frame + 80));
        _mm_store_si128(out, a);
        _mm_store_si128(out + 1, b);
        _mm_store_si128(out + 2, c);
        ctx.r3.u64 = query;
        ctx.r4.u64 = frame + 80;
        ctx.r5.u64 = material;
        ctx.lr = has_include_mask ? AfroGameAddr(0x8264DD44) : AfroGameAddr(0x82397DE4);
        (has_include_mask ? sub_82673818 : sub_82397AE8)(ctx, base);
        if (!ctx.r3.u8) continue;

        // A later hit can supersede an earlier one. Copy its attributes
        // after the callback, including the fourth word of each vertex.
        hit |= ctx.r3.u8;
        for (unsigned j = 0; j < 3; ++j) {
          uint32_t v = REX_LOAD_U32(node + 40) + 20u * REX_LOAD_U16(entry + j * 2);
          REX_STORE_U32(query + 584 + j * 8, REX_LOAD_U32(v + 12));
          REX_STORE_U32(query + 588 + j * 8, REX_LOAD_U32(v + 16));
        }
        REX_STORE_U16(query + 608, REX_LOAD_U16(entry + 6));
      }
    }
    node = REX_LOAD_U32(top);
    top -= 4;
  }
  ctx.r1.u64 = saved_sp;
  ctx.lr = saved_lr;
  ctx.r3.u64 = hit;
}

template <bool has_include_mask>
void Dispatch(PPCContext& ctx, uint8_t* base) {
  if (!REXCVAR_GET(afro_mesh_bounds) || !ctx.r4.u32 || (ctx.r1.u32 & 15) ||
      (ctx.r3.u32 & 15) || (!has_include_mask && !ctx.r5.u32)) {
    (has_include_mask ? __imp__sub_8264DB98 : __imp__sub_82397C78)(ctx, base);
    return;
  }
  WalkMesh<has_include_mask>(ctx, base);
}
}  // namespace

REX_EXTERN(sub_82397C78) { Dispatch<false>(ctx, base); }
REX_EXTERN(sub_8264DB98) { Dispatch<true>(ctx, base); }
#endif
