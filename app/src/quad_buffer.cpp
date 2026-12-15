// Europe executable only. sub_825FB408 reserves a CPU-written stream of
// four 48-byte vertices per quad from sub_821E99A0. The allocator also has
// other callers with different buffer lifetimes. Leave those alone.
#include "afro_region.h"

#if !AFRO_REGION_USA
#include "generated/default/afrorecomp_pch.h"

#include <rex/cvar.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>
#include <rex/thread/mutex.h>

REX_EXTERN(__imp__sub_821E99A0);

REXCVAR_DEFINE_BOOL(afro_quad_buffer, true, "Afro",
                    "Notify ReXGlue of upcoming quad vertex writes at allocation time");

namespace {
// Limit the hint to complete, aligned reservations in the observed physical
// heap. Reject null, wrapped and cross-heap ranges without adding the size.
constexpr bool IsQuadBuffer(uint32_t address, uint32_t size) {
  return address >= 0xA0000000u && address < 0xC0000000u && !(address & 15) &&
         size && size % 192 == 0 && size <= 0xC0000000u - address;
}
static_assert(IsQuadBuffer(0xBE000010u, 192));
static_assert(!IsQuadBuffer(0, 192) && !IsQuadBuffer(0xBE000000u, 0));
static_assert(!IsQuadBuffer(0xBFFFFFF0u, 192) && !IsQuadBuffer(0xBE000000u, 0xFFFFFFC0u));
}  // namespace

REX_EXTERN(sub_821E99A0) {
  const bool quad = ctx.lr == AfroGameAddr(0x825FB8D0) && ctx.r5.u32 == 16;
  const uint32_t size = ctx.r4.u32;
  __imp__sub_821E99A0(ctx, base);
  const uint32_t address = ctx.r3.u32;
  if (!quad || !IsQuadBuffer(address, size) || !REXCVAR_GET(afro_quad_buffer)) return;

  // Run the same write notification used on a first-write fault, including
  // the SDK's normal range coalescing. The SDK checks its watches under the
  // global lock. A page watched again later still faults on the guest store.
  if (auto* memory = rex::system::kernel_memory()) {
    memory->TriggerPhysicalMemoryCallbacks(rex::thread::global_critical_region::AcquireDirect(),
                                           address, size, /*is_write=*/true,
                                           /*unwatch_exact_range=*/false);
  }
}
#endif
