// Guest frame counter + optional frame cap, driven by AfroSwapHook (afro_hooks.toml),
// which runs right before the game's D3D Swap calls VdSwap (once per guest frame).
// Present-interval / Experimental dt hooks also live here (see afro_hooks.toml).
#include "frame_pacing.h"
#include "player_hp_invuln.h"
#include "afro_menu.h"
#include "host_vsync.h"
#include "afro_region.h"  // AfroGameAddr: Europe address -> this disc

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dxgi.h>
#endif

REXCVAR_DEFINE_INT32(afro_fps_cap, 0, "Afro",
                     "Guest frame cap in FPS (0 = off, the game's own pacing)");
REXCVAR_DEFINE_BOOL(afro_fps_log, true, "Afro",
                    "Log guest FPS / dt / present interval every ~2 seconds");

REXCVAR_DEFINE_INT32(afro_present_interval, 2, "Afro",
                     "Guest D3D present interval (2 = original 30 FPS, 1 = unlocked ~60)");

// Off by default: tested 2026-11-09, cutscenes and in-level dialogue play at normal
// speed at 60. Their players add the step of channel 0 (see afro_cine_diag), which
// AfroDtStore1C04b scales; the old 0.0.16 attempts only changed the stored copy.
REXCVAR_DEFINE_BOOL(afro_cutscene_30, false, "Afro",
                    "Experimental (60): play in-engine cutscenes at the original 30 FPS");
// Off by default: tested 2026-11-09, rewriting every 1/30 constant load lost the
// loading-screen "Afro!" voice and broke scripted timing; leaving it alone kept
// enemy spawns and scripts correct.
REXCVAR_DEFINE_BOOL(afro_dt30_rewrite, false, "Afro",
                    "Experimental (60): rewrite the game's 1/30 constant loads to the step "
                    "time (diagnostic switch)");
REXCVAR_DEFINE_BOOL(afro_dt_force_all, false, "Afro",
                    "Experimental (60): old behaviour, force the step over the game's time "
                    "scale and pause too (breaks focus slow motion)");
REXCVAR_DEFINE_STRING(afro_dt_mode, "dynamic", "Afro",
                      "Experimental (60) step time: dynamic = real frame time clamped to "
                      "1/60..1/30 (normal speed when a scene drops below 60), fixed60 = "
                      "always 1/60 (slow motion when the frame rate drops)");
REXCVAR_DEFINE_BOOL(afro_cine_diag, false, "Afro",
                    "Diagnostic: every 2 s, log the entity update functions the game ran, "
                    "the time channel each one got and its average step");
REXCVAR_DEFINE_BOOL(afro_load_diag, false, "Afro",
                    "Diagnostic: log the level loading state machine when it changes");
REXCVAR_DEFINE_BOOL(afro_interlude_full, true, "Afro",
                    "Loading screens: let the lore interlude play one full pass (a button "
                    "skips it once the level is loaded)");
REXCVAR_DEFINE_INT32(afro_interlude_max_s, 60, "Afro",
                     "Loading screens: longest the lore interlude is held, in seconds");
REXCVAR_DEFINE_BOOL(afro_globals_dump, false, "Afro",
                    "Diagnostic: write the guest globals 0x828A0000-0x82900000 to "
                    "afro_globals.bin next to the exe twice a second");

REXCVAR_DEFINE_STRING(afro_tick_mode, "original", "Afro",
                      "Tick mode request: original|force30|force60|varying (flags unmapped)");

REXCVAR_DEFINE_BOOL(afro_fx_dof, true, "Afro", "Game fullscreen effect: depth of field");
REXCVAR_DEFINE_BOOL(afro_fx_bloom, true, "Afro", "Game fullscreen effect: bloom");
REXCVAR_DEFINE_BOOL(afro_fx_sepia, true, "Afro", "Game fullscreen effect: sepia");
REXCVAR_DEFINE_BOOL(afro_fx_blood, true, "Afro", "Game fullscreen effect: blood shader");
REXCVAR_DEFINE_BOOL(afro_fx_focus, true, "Afro", "Game fullscreen effect: focus (slow-mo)");
REXCVAR_DEFINE_BOOL(afro_fx_log, false, "Afro", "Log fullscreen effect state changes");

// Session test aid: block protagonist char-HP loss only. Default OFF.
// Not saved. Enemies are not affected. See docs/PLAYER_INVULN_v0017.md.
REXCVAR_DEFINE_BOOL(afro_player_invuln, false, "Afro",
                    "Test: player char HP does not decrease (session; not a full god-mode)");

// Camera invert (launcher, F1 menu): -1 follows the game's own Options -> Camera
// setting (from its save), 0 default, 1 invert. See InvertTick.
REXCVAR_DEFINE_INT32(afro_invert_x, -1, "Afro",
                     "Camera X axis: -1 as the game's save, 0 default, 1 invert");
REXCVAR_DEFINE_INT32(afro_invert_y, -1, "Afro",
                     "Camera Y axis: -1 as the game's save, 0 default, 1 invert");

// Picture aspect ratio (launcher / F1 / RecompLauncher "aspect", aspect.h), set at
// start-up. 0 or 16:9 = the original picture. Wider: Hor+ (see AfroAspectWidenHook).
REXCVAR_DEFINE_DOUBLE(afro_aspect, 0.0, "Afro",
                      "Picture aspect ratio, Hor+ (0 = 16:9 original; set at start-up)");

namespace {
struct FxFlag { const char* name; uint32_t addr; bool (*on)(); };
const FxFlag kFx[] = {
    {"dof", AfroGameAddr(0x828B0E8E), [] { return (bool)REXCVAR_GET(afro_fx_dof); }},
    {"bloom", AfroGameAddr(0x828B0EBC), [] { return (bool)REXCVAR_GET(afro_fx_bloom); }},
    {"sepia", AfroGameAddr(0x828B0EAB), [] { return (bool)REXCVAR_GET(afro_fx_sepia); }},
    {"blood", AfroGameAddr(0x828B0D1B), [] { return (bool)REXCVAR_GET(afro_fx_blood); }},
    {"focus", AfroGameAddr(0x828B0E94), [] { return (bool)REXCVAR_GET(afro_fx_focus); }},
};
constexpr uint32_t kBloodActive = AfroGameAddr(0x828B0E8F), kBloodMask = AfroGameAddr(0x828B0EA0),
                   kBloodParams = AfroGameAddr(0x828B0D20) + 172;

// Guest timing globals written by sub_826A0AE8:
//   0x828B1C04 = primary sim dt (fixed-step feed for movement) — safe to force to 1/60
//   0x828B1BF0 = measured frame dt — leave alone
//   0x828B1C08 = sometimes a copy of measured dt, sometimes 1.0 time-scale — NEVER force
constexpr uint32_t kDtAddr = AfroGameAddr(0x828B1C04);
constexpr uint32_t kDtMeasuredAddr = AfroGameAddr(0x828B1BF0);
constexpr uint32_t kDtScaleAddr = AfroGameAddr(0x828B1C08);

// Player singleton + the combat HP writer (see docs/PLAYER_INVULN_v0017.md):
//   *(uint32*)0x828E629C = player character
//   player+0x280 = char HP float stored by sub_82666218 at 0x826662D8 and 0x82666308
//   player+0x284 = max HP (ceiling for restores; never written by this code)
//   player+0x7D4 = HP meter object; meter+0x4 is secondary (not the restore target)
//   meter+0x3C = retail "block set-when-new<=0" flag (not sufficient on its own)
// sub_82674030 / VA 0x826740D8 is a codegen label collision, not this writer.
constexpr uint32_t kPlayerPtr = AfroGameAddr(0x828E629C);
constexpr uint32_t kPlayerHpMeterOff = 0x7D4;
constexpr uint32_t kPlayerHpFloatOff = 0x280;
constexpr uint32_t kPlayerHpMaxOff = 0x284;
constexpr uint32_t kMeterCurOff = 0x4;
constexpr uint32_t kMeterBlockLethalOff = 0x3C;
constexpr uint32_t kHpStoreA = AfroGameAddr(0x826662D8);
constexpr uint32_t kHpStoreB = AfroGameAddr(0x82666308);
// bl sub_82663180: the generated LR is 0x82666318, so the bl is the previous word.
constexpr uint32_t kMeterDeathCall = AfroGameAddr(0x82666314);
// Function entry. r3 is still the meter argument, before lfs/fcmpu/ble.
constexpr uint32_t kMeterDeathEntry = AfroGameAddr(0x82663180);
constexpr uint32_t kMeterHp0 = 0;       // float compared with 0
constexpr uint32_t kMeterFlag60 = 60;   // byte cleared on the lethal path
constexpr uint32_t kMeterFlag63 = 63;   // byte set on the lethal path
constexpr uint32_t kInvulnDetailCap = 8;
constexpr float kDt30 = 1.f / 30.f;
constexpr float kDt60 = 1.f / 60.f;

std::string g_fx_last;

uint32_t BE32(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

float ReadGuestFloat(uint32_t addr) {
  auto* mem = rex::system::kernel_memory();
  if (!mem) return 0.f;
  const uint32_t u = rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(addr));
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}

void WriteGuestFloat(uint32_t addr, float f) {
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  uint32_t u;
  std::memcpy(&u, &f, 4);
  rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(addr), u);
}

int ClampedPresentInterval() {
  int v = REXCVAR_GET(afro_present_interval);
  if (v < 1) v = 1;
  if (v > 4) v = 4;
  return v;
}

// In-engine cutscene flags, found by comparing global-memory snapshots with
// screenshots: byte 0x828E6172 is 1 during full in-engine cinematics, byte
// 0x828E6173 is 1 during in-level dialogue scenes, both 0 in gameplay.
constexpr uint32_t kCineFlagAddr = AfroGameAddr(0x828E6172);
bool InCutscene() {
  auto* mem = rex::system::kernel_memory();
  if (!mem || !rex::system::kernel_state()) return false;
  const uint8_t* p = mem->TranslateVirtual<uint8_t*>(kCineFlagAddr);
  return p[0] != 0 || p[1] != 0;
}

// Present interval the game should use now. With afro_cutscene_30, Experimental
// (60) falls back to the original 30 FPS (interval 2, the game's own 1/30 step)
// during cutscenes.
int EffectiveInterval() {
  const int v = ClampedPresentInterval();
  if (v == 1 && REXCVAR_GET(afro_cutscene_30) && InCutscene()) return 2;
  return v;
}

bool Experimental60() { return EffectiveInterval() == 1; }

// Experimental (60) step time. The game steps 0x828B1C04 and its 1/30 constants
// once per present. At a fixed 1/60, a scene that only reaches 30 FPS plays in
// slow motion. Dynamic mode uses the real time between presents (average of the
// last 4, clamped to 1/60..1/30) so the game keeps wall-clock speed.
std::atomic<float> g_step_dt{1.f / 60.f};
float StepDt() {
  if (REXCVAR_GET(afro_dt_mode) == "fixed60") return 1.f / 60.f;
  return g_step_dt.load(std::memory_order_relaxed);
}

const char* TickModeName() {
  const std::string& m = REXCVAR_GET(afro_tick_mode);
  if (m == "force30") return "force30";
  if (m == "force60") return "force60";
  if (m == "varying") return "varying";
  return "original";
}

void TickModeOnce() {
  static bool reported = false;
  if (reported) return;
  reported = true;
  const char* mode = TickModeName();
  if (std::strcmp(mode, "original") == 0) {
    REXLOG_INFO("afro tick_mode=original (guest Force*/AllowVaryingTick flags untouched)");
    return;
  }
  REXLOG_WARN(
      "afro tick_mode={}: Force60HzTick byte mapped at 0x828E63A3 but only a debug-draw "
      "consumer found so far; Force30/Varying/Allow still soft-unmapped. No guest flags "
      "written; only afro_present_interval applies.",
      mode);
}

bool GuestPtrPlausible(uint32_t p) {
  // Guest heap/code window used by this title; reject null / low / clearly wild.
  return p >= 0x10000 && p < 0x90000000;
}

afro_invuln::Hold g_inv_hold;
uint32_t g_inv_clamps = 0;
uint32_t g_inv_restores = 0;
uint32_t g_inv_meter = 0;
uint32_t g_inv_hp_player = 0;    // stfs sites, r31 is the singleton
uint32_t g_inv_hp_other = 0;     // stfs sites, r31 is some other entity
uint32_t g_inv_call_player = 0;  // bl site, r31 is the singleton
uint32_t g_inv_call_other = 0;   // bl site, r31 is some other entity
uint32_t g_inv_gate_match = 0;   // death entry, r3 is the player meter
uint32_t g_inv_gate_miss = 0;    // death entry, r3 is not the player meter
uint32_t g_inv_lethal = 0;       // player meter+0 was <= 0 at the death entry
uint32_t g_inv_detail = 0;
bool g_inv_suppress = false;
bool g_inv_logged_on = false;
bool g_inv_logged_off = false;
bool g_inv_logged_ready = false;
bool g_inv_logged_miss = false;
bool g_inv_logged_meter = false;
bool g_inv_logged_hp_other = false;
bool g_inv_logged_call_other = false;
bool g_inv_logged_gate_miss = false;
bool g_inv_logged_lethal = false;

bool InvulnAllowDetail() {
  if (g_inv_detail < kInvulnDetailCap) {
    ++g_inv_detail;
    return true;
  }
  if (!g_inv_suppress) {
    g_inv_suppress = true;
    REXLOG_INFO(
        "afro invuln: further detail suppressed (cap {}); "
        "clamps/restores stay on the ~2s fps line",
        kInvulnDetailCap);
  }
  return false;
}

void InvulnResetSession() {
  g_inv_hold = {};
  g_inv_logged_ready = false;
  g_inv_logged_miss = false;
  g_inv_logged_meter = false;
}

std::string InvulnFpsSuffix() {
  const bool on = (bool)REXCVAR_GET(afro_player_invuln);
  const bool any = g_inv_clamps || g_inv_restores || g_inv_meter || g_inv_hp_player ||
                   g_inv_hp_other || g_inv_call_player || g_inv_call_other ||
                   g_inv_gate_match || g_inv_gate_miss || g_inv_lethal;
  if (!on && !any) return {};
  // hpP/hpO: char-HP stores whose base is / isn't the singleton.
  // callP/callO: the death call with r31 matching / not matching.
  // gateM/gateX: death entry whose meter is / isn't *(player+0x7D4).
  // lethal: that player meter was <= 0 before the compare.
  return "  invuln=" + std::string(on ? "on" : "off") +
         " clamps=" + std::to_string(g_inv_clamps) +
         " restores=" + std::to_string(g_inv_restores) +
         " meter_guards=" + std::to_string(g_inv_meter) +
         " hpP=" + std::to_string(g_inv_hp_player) +
         " hpO=" + std::to_string(g_inv_hp_other) +
         " callP=" + std::to_string(g_inv_call_player) +
         " callO=" + std::to_string(g_inv_call_other) +
         " gateM=" + std::to_string(g_inv_gate_match) +
         " gateX=" + std::to_string(g_inv_gate_miss) +
         " lethal=" + std::to_string(g_inv_lethal);
}

void PlayerInvulnTick() {
  const bool on = (bool)REXCVAR_GET(afro_player_invuln);
  if (!on) {
    if (g_inv_logged_on && !g_inv_logged_off && InvulnAllowDetail())
      REXLOG_INFO("afro invuln: disabled (player HP store hook off)");
    g_inv_logged_off = g_inv_logged_on;
    g_inv_logged_on = false;
    InvulnResetSession();
    return;
  }
  if (!g_inv_logged_on) {
    g_inv_logged_on = true;
    g_inv_logged_off = false;
    if (InvulnAllowDetail())
      REXLOG_INFO(
          "afro invuln: cvar ON — char stfs @0x{:08X}/@0x{:08X}; "
          "meter+0 guard before bl @0x{:08X} and at sub_82663180 entry @0x{:08X}. "
          "Death test is meter+0<=0, not f1. Enemies unchanged.",
          kHpStoreA, kHpStoreB, kMeterDeathCall, kMeterDeathEntry);
  }
  if (!rex::system::kernel_state()) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;

  const uint32_t player =
      rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(kPlayerPtr));
  if (!GuestPtrPlausible(player)) {
    if (!g_inv_logged_miss) {
      g_inv_logged_miss = true;
      if (InvulnAllowDetail())
        REXLOG_INFO("afro invuln: player ptr not ready (0x{:08X})", player);
    }
    return;
  }
  const uint32_t meter = rex::memory::load_and_swap<uint32_t>(
      mem->TranslateVirtual(player + kPlayerHpMeterOff));
  // Secondary retail gate only. The combat writer does not honor it.
  if (GuestPtrPlausible(meter)) {
    *mem->TranslateVirtual<uint8_t*>(meter + kMeterBlockLethalOff) = 1;
  } else if (!g_inv_logged_meter) {
    g_inv_logged_meter = true;
    if (InvulnAllowDetail())
      REXLOG_INFO("afro invuln: meter ptr bad (player=0x{:08X} meter=0x{:08X})",
                  player, meter);
  }

  const float cur = ReadGuestFloat(player + kPlayerHpFloatOff);
  const float hp_max = ReadGuestFloat(player + kPlayerHpMaxOff);
  const float meter_hp =
      GuestPtrPlausible(meter) ? ReadGuestFloat(meter + kMeterCurOff) : 0.f;
  const afro_invuln::FallbackDecision decision =
      afro_invuln::DecideFallback(g_inv_hold, cur, hp_max);

  if (!g_inv_logged_ready && g_inv_hold.value >= 0.f) {
    g_inv_logged_ready = true;
    if (InvulnAllowDetail())
      REXLOG_INFO(
          "afro invuln: player=0x{:08X} hp_char={:.1f} hp_max={:.1f} hold={:.1f} "
          "meter={:.1f} (char HP is the restore source; meter/+0x{:X} is secondary)",
          player, cur, hp_max, g_inv_hold.value, meter_hp, kMeterBlockLethalOff);
  }

  if (decision.action != afro_invuln::FallbackAction::kWriteChar) return;
  if (!std::isfinite(decision.value)) return;
  // Char HP only. Do not write the meter and do not raise player+0x284.
  WriteGuestFloat(player + kPlayerHpFloatOff, decision.value);
  ++g_inv_restores;
  if (InvulnAllowDetail())
    REXLOG_INFO(
        "afro invuln: player HP fallback {:.1f} -> {:.1f} "
        "(hp_max {:.1f} player=0x{:08X})",
        cur, decision.value, hp_max, player);
}

void FxTick() {
  if (!rex::system::kernel_state()) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  auto at = [&](uint32_t a) { return mem->TranslateVirtual<uint8_t*>(a); };
  static bool reported = false;
  if (!reported) {
    reported = true;
    std::string off;
    for (auto& f : kFx) if (!f.on()) off += std::string(f.name) + " ";
    REXLOG_INFO("afro fx: forced off: {}", off.empty() ? "none" : off);
  }
  std::string st;
  for (auto& f : kFx) {
    uint8_t* b = at(f.addr);
    if (!f.on()) *b = 0;
    st += std::string(f.name) + "=" + std::to_string(*b) + " ";
  }
  st += "blood_active=" + std::to_string(*at(kBloodActive)) +
        " blood_mask=" + std::to_string(BE32(at(kBloodMask))) + " params=";
  bool bad = false;
  for (int i = 0; i < 13; ++i) {
    uint32_t u = BE32(at(kBloodParams + i * 4));
    float f;
    std::memcpy(&f, &u, 4);
    if (!std::isfinite(f)) bad = true;
    char buf[24];
    std::snprintf(buf, sizeof buf, "%g,", f);
    st += buf;
  }
  if (bad) st += " NONFINITE";
  if (REXCVAR_GET(afro_fx_log) && st != g_fx_last) {
    REXLOG_INFO("afro fx: {}", st);
    g_fx_last = st;
  }
}

using clk = std::chrono::steady_clock;
std::mutex g_mu;
uint64_t g_frames = 0;
clk::time_point g_next;
clk::time_point g_win_start;
uint64_t g_win_frames = 0;
double g_fps = 0, g_ft_ms = 0;
clk::time_point g_last;
std::atomic<int> g_seen_interval{-1};
std::atomic<int> g_dt_feed_logged{0};
// sub_82676300 timeType convert: mode0=*1/30, mode1=*1/60, mode2=passthrough, 3/4=other
std::atomic<uint64_t> g_cine_mode_counts[5]{};

// afro_cine_diag: per (update function, time channel, dispatch loop) call counts.
// sub_826864A8 walks the entity updaters each frame and passes each one
// channel[i] of 0x828B1C94: 0 = game step (0x828B1C04), 1 = real time clamped to
// 1/60..1/15 (0x828B1C08), 2 = measured time (0x828B1BF0).
struct UpdDiag { uint32_t fn; uint32_t ch; uint64_t n; double dt_sum; };
std::mutex g_diag_mu;
std::vector<UpdDiag> g_diag;
void UpdDiagAdd(uint32_t fn, uint32_t ch, double dt) {
  std::lock_guard lk(g_diag_mu);
  for (auto& d : g_diag)
    if (d.fn == fn && d.ch == ch) { ++d.n; d.dt_sum += dt; return; }
  g_diag.push_back({fn, ch, 1, dt});
}
void UpdDiagFlush(bool cine) {
  std::vector<UpdDiag> v;
  {
    std::lock_guard lk(g_diag_mu);
    v.swap(g_diag);
  }
  std::sort(v.begin(), v.end(), [](const UpdDiag& a, const UpdDiag& b) { return a.n > b.n; });
  std::string out;
  for (size_t i = 0; i < v.size() && i < 32; ++i) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), " %08X/%s%u x%llu dt=%.5f", v[i].fn,
                  (v[i].ch & 0x100) ? "B" : "A", v[i].ch & 0xFF,
                  (unsigned long long)v[i].n, v[i].dt_sum / double(v[i].n));
    out += buf;
  }
  REXLOG_INFO("afro upd{}: {} kinds:{}", cine ? " (cutscene)" : "", v.size(), out);
}

// Experimental: primary sim dt at 0x828B1C04 + 1/30 const→1/60 loads.
// feb8ba6 also forced 1BF0/1C08 (1C08 is sometimes 1.0 scale) → ~4x cutscenes.
// 92f93d1 dropped const rewrites → intro still too fast (per-present 1/30 steps).
void ForceExperimentalPrimaryDt() {
  if (!Experimental60()) return;
  if (!rex::system::kernel_state()) return;
  if (REXCVAR_GET(afro_dt_force_all)) WriteGuestFloat(kDtAddr, StepDt());
  if (g_dt_feed_logged.exchange(1) == 0) {
    REXLOG_INFO(
        "afro dt: Experimental feed mode={} (now {:.6f}s) -> 0x828B1C04 only "
        "(1BF0 measured + 1C08 scale untouched; 1/30 const loads -> same step)",
        REXCVAR_GET(afro_dt_mode), StepDt());
  }
}

void ForceDevicePresentInterval(uint32_t device) {
  if (device < 0x1000) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  const int v = EffectiveInterval();
  rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(device + 0x3c),
                                        static_cast<uint32_t>(v));
  if (v == 1) {
    const uint32_t flags6c =
        rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(device + 0x6c));
    if (flags6c & 0x200)
      rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(device + 0x6c),
                                            flags6c & ~uint32_t(0x200));
  }
  const int prev = g_seen_interval.load(std::memory_order_relaxed);
  g_seen_interval.store(v, std::memory_order_relaxed);
  if (prev < 0) {
    const uint32_t flags6c =
        rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(device + 0x6c));
    REXLOG_INFO(
        "afro present: device+0x3c interval={} (cvar afro_present_interval={}) "
        "device+0x6c=0x{:08X} bit0x200={} (forced each Swap)",
        v, REXCVAR_GET(afro_present_interval), flags6c, (flags6c & 0x200) ? 1 : 0);
  }
}

// Diagnostic recorder (afro_globals_dump): every 30 guest frames, appends
// [u32 'AFGD'][u32 frame][u64 Unix time in ms][kDumpLen bytes, guest byte order]
// to afro_globals.bin in the working directory. Used offline to find the flag
// that marks in-engine cutscenes (compare with screenshots taken meanwhile).
constexpr uint32_t kDumpBase = AfroGameAddr(0x828A0000);
constexpr uint32_t kDumpLen = 0x60000;
void GlobalsDumpTick(uint64_t frame) {
  if (!REXCVAR_GET(afro_globals_dump) || frame % 30) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  static FILE* f = nullptr;
  if (!f) {
    f = std::fopen("afro_globals.bin", "wb");
    if (!f) return;
    REXLOG_INFO("afro globals dump: 0x{:08X}+0x{:X} every 30 frames -> afro_globals.bin",
                kDumpBase, kDumpLen);
  }
  const uint32_t magic = 0x44474641;  // "AFGD"
  const uint32_t fr = uint32_t(frame);
  const uint64_t ms = uint64_t(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now().time_since_epoch()).count());
  std::fwrite(&magic, 4, 1, f);
  std::fwrite(&fr, 4, 1, f);
  std::fwrite(&ms, 8, 1, f);
  std::fwrite(mem->TranslateVirtual(kDumpBase), 1, kDumpLen, f);
  std::fflush(f);
}

// Diagnostic (afro_load_diag): logs the level transition state machine
// (sub_8265D4B8, state at 0x828E62C0) and its companions whenever one changes.
void LoadDiagTick(uint64_t frame) {
  if (!REXCVAR_GET(afro_load_diag)) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  struct W { uint32_t addr; int size; const char* name; };
  static const W kW[] = {
      {AfroGameAddr(0x828E62C0), 4, "state"},   {AfroGameAddr(0x828B3068), 4, "obj3068"}, {AfroGameAddr(0x828E62BC), 4, "obj62BC"},
      {AfroGameAddr(0x828E62A5), 1, "b62A5"},   {AfroGameAddr(0x828E62A7), 1, "b62A7"},   {AfroGameAddr(0x828B2D39), 1, "b2D39"},
      {AfroGameAddr(0x82897B20), 1, "b7B20"},   {AfroGameAddr(0x828B2E5C), 4, "w2E5C"},   {AfroGameAddr(0x828E62DA), 1, "b62DA"},
      {AfroGameAddr(0x828B2E50), 4, "cb2E50"},
  };
  static uint32_t last[sizeof(kW) / sizeof(kW[0])];
  static bool init = false;
  bool changed = !init;
  uint32_t now[sizeof(kW) / sizeof(kW[0])];
  for (size_t i = 0; i < sizeof(kW) / sizeof(kW[0]); ++i) {
    if (!kW[i].addr) {  // not on this disc (app/regions)
      now[i] = 0;
      continue;
    }
    now[i] = kW[i].size == 4
                 ? rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(kW[i].addr))
                 : *mem->TranslateVirtual<uint8_t*>(kW[i].addr);
    changed = changed || now[i] != last[i];
  }
  if (!changed) return;
  init = true;
  std::string s;
  for (size_t i = 0; i < sizeof(kW) / sizeof(kW[0]); ++i) {
    s += fmt::format(" {}={:X}", kW[i].name, now[i]);
    last[i] = now[i];
  }
  const uint32_t count =
      rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(AfroGameAddr(0x828B3070)));
  REXLOG_INFO("afro load: frame {}{} count={}", frame, s, int32_t(count));
}

// The loading interlude helpers of rexruntime
// (patches/rexglue/zzzzzzzzzz-afro-interlude.patch), looked up by name at run time:
// the setup links this exe against the prebuilt SDK, whose import library does not
// have patch-added functions. Without them the interlude is not held (as "Fast").
namespace afro_rt {
struct Fns {
  uint32_t (*button_presses)() = nullptr;
  uint32_t (*dialog_open_count)() = nullptr;
  uint64_t (*dialog_open_hash)(uint32_t) = nullptr;
  double (*voice_silence_seconds)() = nullptr;
  bool ok = false;
};
const Fns& Get() {
  static const Fns fns = [] {
    Fns f;
#ifdef _WIN32
    if (HMODULE m = GetModuleHandleW(L"rexruntime.dll")) {
      f.button_presses = reinterpret_cast<uint32_t (*)()>(GetProcAddress(m, "afro_button_presses"));
      f.dialog_open_count = reinterpret_cast<uint32_t (*)()>(GetProcAddress(m, "afro_dialog_open_count"));
      f.dialog_open_hash = reinterpret_cast<uint64_t (*)(uint32_t)>(GetProcAddress(m, "afro_dialog_open_hash"));
      f.voice_silence_seconds = reinterpret_cast<double (*)()>(GetProcAddress(m, "afro_voice_silence_seconds"));
    }
#endif
    f.ok = f.button_presses && f.dialog_open_count && f.dialog_open_hash && f.voice_silence_seconds;
    if (!f.ok) REXLOG_WARN("afro interlude: rexruntime.dll lacks the interlude helpers; loading screens stay fast");
    return f;
  }();
  return fns;
}
bool Available() { return Get().ok; }
uint32_t AfroButtonPresses() { return Get().ok ? Get().button_presses() : 0; }
uint32_t AfroDialogOpenCount() { return Get().ok ? Get().dialog_open_count() : 0; }
uint64_t AfroDialogOpenHash(uint32_t i) { return Get().ok ? Get().dialog_open_hash(i) : 0; }
double AfroVoiceSilenceSeconds() { return Get().ok ? Get().voice_silence_seconds() : 1e9; }
}  // namespace afro_rt

// True while InterludeTick holds the lore after the level loaded.
std::atomic<bool> g_lore_hold{false};

// Loading interlude (afro_interlude_full). While a level loads, the transition
// state machine (sub_8265D4B8, state at 0x828E62C0) shows a lore interlude in
// state 6; the level-loaded callback (sub_8265AEF0) sets state 7 and a new fade
// target at once, so on PC (loads in ~1 s) the lore is cut. The interlude loops
// its voice lines for loads of any length, or plays them once and goes quiet:
// hold state 6 (and its fade target) until the first voice line comes round
// again (one full pass), the voice has been silent 9 s after a line, a button
// is pressed after the level loaded, or the time cap; then apply what the
// callback set.
void InterludeTick() {
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  auto u32 = [&](uint32_t a) {
    return rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(a));
  };
  auto put = [&](uint32_t a, uint32_t v) {
    rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(a), v);
  };
  constexpr uint32_t kState = AfroGameAddr(0x828E62C0), kFadeTarget = AfroGameAddr(0x82898D7C);
  static bool in6 = false, pending = false, done = false;
  static uint32_t last_target = 0, pending_target = 0, dialog_base = 0, press_base = 0;
  static clk::time_point t6{}, loaded{};
  const uint32_t state = u32(kState);
  const auto now = clk::now();
  if (state == 6 && !in6) {
    in6 = true;
    done = false;
    t6 = now;
    dialog_base = afro_rt::AfroDialogOpenCount();
  }
  if (state == 6 && !pending) last_target = u32(kFadeTarget);
  if (state == 7 && in6 && !pending && !done && REXCVAR_GET(afro_interlude_full) &&
      afro_rt::Available()) {
    pending = true;
    loaded = now;
    press_base = afro_rt::AfroButtonPresses();
    pending_target = u32(kFadeTarget);
    put(kState, 6);
    put(kFadeTarget, last_target);
    REXLOG_INFO("afro interlude: level loaded after {:.1f} s, the lore keeps playing",
                std::chrono::duration<double>(now - t6).count());
  }
  if (pending) {
    const char* why = nullptr;
    if (u32(kState) != 6) {
      why = "state changed";
    } else {
      const uint32_t n = afro_rt::AfroDialogOpenCount();
      if (n >= dialog_base + 2) {
        const uint64_t first = afro_rt::AfroDialogOpenHash(dialog_base);
        if (afro_rt::AfroDialogOpenHash(n - 1) == first) why = "full pass";
      }
      // Linear lore (Okiku's) plays its lines once and then stays quiet; the
      // longest pause inside a looping one is about 7 s.
      if (!why && n > dialog_base && afro_rt::AfroVoiceSilenceSeconds() >= 9.0)
        why = "lore ended";
      if (!why && afro_rt::AfroButtonPresses() != press_base) why = "button";
      if (!why && now - t6 >= std::chrono::seconds(std::max(REXCVAR_GET(afro_interlude_max_s), 5)))
        why = "time cap";
    }
    if (why) {
      pending = false;
      done = true;
      if (u32(kState) == 6) {
        put(kFadeTarget, pending_target);
        put(kState, 7);
      }
      REXLOG_INFO("afro interlude: continue ({}) after {:.1f} s", why,
                  std::chrono::duration<double>(now - t6).count());
    }
  }
  // After the interlude the game fades out (7), fades the interlude back in while
  // the "Afro!" screen gets ready (8, 9), then fades out again (10). Keep it
  // faded through 8 and 9 so the lore does not flash back before the eyes.
  if (in6 && (state == 8 || state == 9) && REXCVAR_GET(afro_interlude_full)) {
    put(kFadeTarget, u32(AfroGameAddr(0x82045F6C)));  // the full-fade value states 7 and 10 use
  }
  if (!pending && state != 6 && state != 7 && state != 8 && state != 9) in6 = false;
  g_lore_hold.store(pending, std::memory_order_relaxed);
}

// "Press any button to continue" in the game language (user_language: 1 en,
// 4 fr, 5 es, 6 it).
const char16_t* LoreContinueText() {
  const int lang = std::atoi(rex::cvar::GetFlagByName("user_language").c_str());
  switch (lang) {
    case 5: return u"Pulsa cualquier botón para continuar";
    case 4: return u"Appuie sur un bouton pour continuer";
    case 6: return u"Premi un tasto per continuare";
    default: return u"Press any button to continue";
  }
}

void PatchPrimaryDtStore(PPCRegister& base, PPCRegister& f, int32_t offset) {
  if (!Experimental60()) return;
  // Only the primary sim-dt slot (7172 == 0x1C04).
  if (offset != 7172) return;
  const float step = StepDt();
  f.f64 = double(step);
  if (base.u32 < 0x1000) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  uint32_t u;
  std::memcpy(&u, &step, 4);
  rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(base.u32 + offset), u);
  ForceExperimentalPrimaryDt();
}

// Camera invert. The game's camera code (0x827BA0xx) reads two bytes every
// frame: X at 0x8285CCBF (1 default, 0 invert) and Y at 0x828E55EB (0 default,
// 1 invert). Its Options -> Camera menu shows, and its save stores, the
// profile's byte 13 (bit 1 X invert, bit 0 Y invert; profile pointer at
// 0x829F9470 = 0x829F92D0 + 416, as in the menu's setter sub_82682538), which
// sub_8269B2E8 copies into the two bytes when the save is read (hook below).
// The setting (afro_invert_x/_y, afro_language.cfg invert_x/invert_y) is put
// over both, so the game's next save keeps it; a change made in the game's own
// Camera menu is taken back into the setting. Unset (-1): the save's value is
// taken as the setting.
// USA disc (older build): its menu and save have Y only (byte 13 non-zero =
// invert), but its camera code reads the X byte too, so X works from here and
// is never written to the profile.
struct InvertAxis {
  const char* cvar;
  const char* key;
  uint32_t addr;
  uint8_t invert_value;  // byte value meaning "invert"
  uint8_t profile_mask;  // bits of profile byte 13 for this axis; 0: not in the profile
  uint8_t profile_set;   // value written under the mask for "invert"
};
const InvertAxis kInvert[2] = {
    {"afro_invert_x", "invert_x", AfroGameAddr(0x8285CCBF), 0, AFRO_REGION_USA ? 0 : 2, 2},
    // USA: the whole byte is Y (a Europe save with X invert, 2, is Y invert there).
    {"afro_invert_y", "invert_y", AfroGameAddr(0x828E55EB), 1, AFRO_REGION_USA ? 0xFF : 1, 1},
};
constexpr uint32_t kProfilePtr = AfroGameAddr(0x829F9470);
constexpr uint32_t kProfileCameraByte = 13;
int g_invert_seen[2] = {-1, -1};     // value last seen in (or written to) the game
int g_invert_applied[2] = {-1, -1};  // setting last applied

int InvertWant(int i) {
  const int v = i == 0 ? REXCVAR_GET(afro_invert_x) : REXCVAR_GET(afro_invert_y);
  return v < 0 ? -1 : (v ? 1 : 0);
}
int InvertRead(int i) {
  auto* mem = rex::system::kernel_memory();
  const uint8_t b = *mem->TranslateVirtual<uint8_t*>(kInvert[i].addr);
  return b == kInvert[i].invert_value ? 1 : 0;
}
void InvertWrite(int i, int inv) {
  auto* mem = rex::system::kernel_memory();
  const uint8_t inv_b = kInvert[i].invert_value;
  *mem->TranslateVirtual<uint8_t*>(kInvert[i].addr) = inv ? inv_b : uint8_t(inv_b ^ 1);
  const uint32_t profile = rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(kProfilePtr));
  const InvertAxis& a = kInvert[i];
  if (a.profile_mask && profile >= 0x1000) {
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(profile + kProfileCameraByte);
    *p = uint8_t((*p & ~a.profile_mask) | (inv ? a.profile_set : 0));
  }
}
// The profile's copy of the axis (what the game's menu shows), -1 without a
// profile or when the profile has no copy of it.
int InvertProfile(int i) {
  auto* mem = rex::system::kernel_memory();
  const uint32_t profile = rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(kProfilePtr));
  if (!kInvert[i].profile_mask || profile < 0x1000) return -1;
  return (*mem->TranslateVirtual<uint8_t*>(profile + kProfileCameraByte) & kInvert[i].profile_mask) ? 1 : 0;
}
// The profile copy disagrees with the setting (an axis with no copy never does).
bool InvertProfileDiffers(int i, int want) {
  const int p = InvertProfile(i);
  return p >= 0 && p != want;
}
// The game changed the axis: make it the setting (and the cfg value the
// launcher and the F1 menu show).
void InvertAdopt(int i, int inv, const char* why) {
  const std::string v = inv ? "1" : "0";
  rex::cvar::SetFlagByName(kInvert[i].cvar, v);
  afro::CfgStore(kInvert[i].key, v);
  g_invert_applied[i] = inv;
  REXLOG_INFO("afro camera: {} {} ({})", kInvert[i].key, inv ? "invert" : "default", why);
}

// Per frame (present hook): apply a new setting (launcher at start, F1 menu),
// or take in a change made in the game's Camera menu. That menu sets the flag
// and the profile bit together; the game's start-up defaults (sub_8269B9A8,
// before the save is read) set only the flag, and are overwritten again.
void InvertTick() {
  if (!rex::system::kernel_memory()) return;
  for (int i = 0; i < 2; ++i) {
    const int want = InvertWant(i);
    const int cur = InvertRead(i);
    if (want >= 0 && want != g_invert_applied[i]) {
      g_invert_applied[i] = want;
      if (cur != want) {
        InvertWrite(i, want);
        REXLOG_INFO("afro camera: {} set to {}", kInvert[i].key, want ? "invert" : "default");
      }
      g_invert_seen[i] = want;
      continue;
    }
    if (cur == g_invert_seen[i]) continue;
    if (g_invert_seen[i] >= 0 && InvertProfile(i) == cur) {
      InvertAdopt(i, cur, "game menu");
      g_invert_seen[i] = cur;
    } else if (want >= 0) {
      InvertWrite(i, want);
      g_invert_seen[i] = want;
    } else {
      g_invert_seen[i] = cur;
    }
  }
}
}  // namespace

// sub_8269B2E8 has just copied the save's camera bytes (profile byte 13) into
// the game: put the setting back over them, or take them as the setting.
void AfroInvertProfileHook(PPCRegister& r29) {
  (void)r29;
  if (!rex::system::kernel_memory()) return;
  for (int i = 0; i < 2; ++i) {
    const int want = InvertWant(i);
    const int cur = InvertRead(i);
    if (want < 0) {
      InvertAdopt(i, cur, "from the save");
    } else if (cur != want || InvertProfileDiffers(i, want)) {
      InvertWrite(i, want);
      REXLOG_INFO("afro camera: {} {} over the save", kInvert[i].key,
                  want ? "invert" : "default");
    }
    g_invert_seen[i] = want < 0 ? cur : want;
  }
}

// sub_8269B9A8 has just reset the profile to its defaults (at start-up, before
// the save is read): put the setting back, take nothing from the defaults.
void AfroInvertDefaultsHook(PPCRegister& r10) {
  (void)r10;
  if (!rex::system::kernel_memory()) return;
  for (int i = 0; i < 2; ++i) {
    const int want = InvertWant(i);
    const int cur = InvertRead(i);
    if (want >= 0 && (cur != want || InvertProfileDiffers(i, want))) InvertWrite(i, want);
    g_invert_seen[i] = want < 0 ? cur : want;
  }
}

void AfroPresentIntervalHook(PPCRegister& r11) {
  r11.u64 = static_cast<uint64_t>(EffectiveInterval());
}

void AfroPresentIntervalHook2(PPCRegister& r11) {
  r11.u64 = static_cast<uint64_t>(EffectiveInterval());
}

void AfroPresentBitHook(PPCRegister& r10) {
  if (EffectiveInterval() == 1)
    r10.u64 = r10.u32 & ~uint32_t(0x200);
}

void AfroPresentIntervalConsumeHook(PPCRegister& r29) {
  const int v = EffectiveInterval();
  r29.u64 = static_cast<uint64_t>(v);
  g_seen_interval.store(v, std::memory_order_relaxed);
  PlayerInvulnTick();
}

// sub_82666218 stfs f0,640(r31) at 0x826662D8 and 0x82666308 (char HP, +0x280).
// afro_hooks.toml omits after_instruction, so this runs BEFORE the store and
// f0 is what stfs writes. Same symbol at both sites. Not sub_82674030.
void AfroPlayerHpStoreHook(PPCRegister& r31, PPCRegister& f0) {
  if (!(bool)REXCVAR_GET(afro_player_invuln)) return;
  if (!rex::system::kernel_state()) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  const uint32_t player =
      rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(kPlayerPtr));
  // Any other entity, including enemies, keeps the guest f0.
  if (!GuestPtrPlausible(player) || r31.u32 != player) {
    if (GuestPtrPlausible(r31.u32)) {
      ++g_inv_hp_other;
      if (!g_inv_logged_hp_other) {
        g_inv_logged_hp_other = true;
        REXLOG_INFO(
            "afro invuln: hp store not the singleton r31=0x{:08X} player=0x{:08X} f0={:.1f}",
            r31.u32, player, static_cast<float>(f0.f64));
      }
    }
    return;
  }
  ++g_inv_hp_player;

  const float cur = ReadGuestFloat(player + kPlayerHpFloatOff);
  const float hp_max = ReadGuestFloat(player + kPlayerHpMaxOff);
  const float incoming = static_cast<float>(f0.f64);
  const afro_invuln::StoreDecision decision =
      afro_invuln::DecideStore(g_inv_hold, incoming, cur, hp_max);
  if (decision.action != afro_invuln::StoreAction::kReplace) return;
  if (!std::isfinite(decision.value)) return;
  f0.f64 = static_cast<double>(decision.value);
  ++g_inv_clamps;
  if (InvulnAllowDetail())
    REXLOG_INFO(
        "afro invuln: player HP store {:.1f} -> {:.1f} "
        "(char {:.1f} hp_max {:.1f} hold {:.1f} player=0x{:08X})",
        incoming, decision.value, cur, hp_max, g_inv_hold.value, player);
}

// Writes player meter+0 only. f1 is intentionally not a parameter: sub_82663180
// compares the loaded meter+0 (f0) with 0, then ble to the lethal block.
void GuardPlayerMeter(uint32_t meter, uint32_t player) {
  if (!GuestPtrPlausible(meter) || !GuestPtrPlausible(player)) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  const uint32_t player_meter = rex::memory::load_and_swap<uint32_t>(
      mem->TranslateVirtual(player + kPlayerHpMeterOff));
  if (meter != player_meter) return;
  const float meter0 = ReadGuestFloat(meter + kMeterHp0);
  const float hp_max = ReadGuestFloat(player + kPlayerHpMaxOff);
  const float char_hp = ReadGuestFloat(player + kPlayerHpFloatOff);
  const afro_invuln::MeterDecision decision =
      afro_invuln::DecideMeter(g_inv_hold, meter0, char_hp, hp_max);
  if (!decision.write || !std::isfinite(decision.value) || !(decision.value > 0.f)) return;
  WriteGuestFloat(meter + kMeterHp0, decision.value);
  ++g_inv_meter;
  if (InvulnAllowDetail()) {
    const uint8_t flag60 = *mem->TranslateVirtual<uint8_t*>(meter + kMeterFlag60);
    const uint8_t flag63 = *mem->TranslateVirtual<uint8_t*>(meter + kMeterFlag63);
    REXLOG_INFO(
        "afro invuln: meter+0 {:.1f} -> {:.1f} lethal_skip={} "
        "meter+60={} meter+63={} player=0x{:08X}",
        meter0, decision.value, decision.lethal ? 1 : 0, flag60, flag63, player);
  }
}

uint32_t LoadPlayerSingleton() {
  if (!rex::system::kernel_state()) return 0;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return 0;
  return rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(kPlayerPtr));
}

// Before bl 0x82663180 in sub_82666218. r31 is the entity, r3 is the meter.
void AfroPlayerMeterBeforeDeathCall(PPCRegister& r31, PPCRegister& r3) {
  if (!(bool)REXCVAR_GET(afro_player_invuln)) return;
  const uint32_t player = LoadPlayerSingleton();
  if (!GuestPtrPlausible(player) || r31.u32 != player) {
    if (GuestPtrPlausible(r31.u32)) {
      ++g_inv_call_other;
      if (!g_inv_logged_call_other) {
        g_inv_logged_call_other = true;
        REXLOG_INFO(
            "afro invuln: death call not the singleton r31=0x{:08X} player=0x{:08X} r3=0x{:08X}",
            r31.u32, player, r3.u32);
      }
    }
    return;
  }
  ++g_inv_call_player;
  GuardPlayerMeter(r3.u32, player);
}

// First instruction of sub_82663180. r3 is the meter argument. Memory is
// repaired before lfs f0,0(r31) / fcmpu / ble loc_8266320C.
void AfroPlayerMeterDeathGate(PPCRegister& r3) {
  if (!(bool)REXCVAR_GET(afro_player_invuln)) return;
  const uint32_t player = LoadPlayerSingleton();
  if (!GuestPtrPlausible(player)) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  const uint32_t player_meter = rex::memory::load_and_swap<uint32_t>(
      mem->TranslateVirtual(player + kPlayerHpMeterOff));
  if (!GuestPtrPlausible(player_meter) || r3.u32 != player_meter) {
    ++g_inv_gate_miss;
    if (!g_inv_logged_gate_miss) {
      g_inv_logged_gate_miss = true;
      REXLOG_INFO(
          "afro invuln: death entry meter is not player+0x7D4 r3=0x{:08X} "
          "player_meter=0x{:08X} player=0x{:08X}",
          r3.u32, player_meter, player);
    }
    return;
  }
  ++g_inv_gate_match;
  const float meter0 = ReadGuestFloat(r3.u32 + kMeterHp0);
  if (!std::isfinite(meter0) || meter0 <= 0.f) {
    ++g_inv_lethal;
    if (!g_inv_logged_lethal) {
      g_inv_logged_lethal = true;
      REXLOG_INFO(
          "afro invuln: player meter+0 is {:.1f} at the death entry "
          "(<=0 is the lethal compare) player=0x{:08X}",
          meter0, player);
    }
  }
  GuardPlayerMeter(r3.u32, player);
}

// sub_826A0xxx writes 0x828B1C04 three times per frame:
//   a) a raw base value
//   b) 0x828B1BEC x a / (frame-time terms): a fixed step per frame, 1/30 in the
//      original game, smaller while focus slows time
//   c) 0 while the game is frozen (flag 0x828E5697)
// (a) is left alone. (b) is scaled by real frame time / (1/30), which keeps focus
// and any other game time scale. (c) is left alone so the freeze stays.
// Tested 2026-11-09: forcing all three lost focus slow motion; patching only (a)
// made the whole game speed follow the frame rate.
void AfroDtStore1C04a(PPCRegister& r28, PPCRegister& f0) {
  if (REXCVAR_GET(afro_dt_force_all)) PatchPrimaryDtStore(r28, f0, 7172);
}
void AfroDtStore1C04b(PPCRegister& r28, PPCRegister& f31) {
  if (REXCVAR_GET(afro_dt_force_all)) {
    PatchPrimaryDtStore(r28, f31, 7172);
    return;
  }
  if (!Experimental60() || r28.u32 < 0x1000) return;
  const float scaled = float(f31.f64) * StepDt() * 30.f;
  f31.f64 = double(scaled);
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  uint32_t u;
  std::memcpy(&u, &scaled, 4);
  rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(r28.u32 + 7172), u);
}
void AfroDtStore1C04c(PPCRegister& r28, PPCRegister& f31) {
  if (REXCVAR_GET(afro_dt_force_all)) PatchPrimaryDtStore(r28, f31, 7172);
}

// Constant-pool 1/30 (0x820EB774) -> 1/60 when Experimental. Anim/cutscene timelines
// that step once per present (or convert frame counts to seconds) need this; leaving
// them at 1/30 with interval=1 made the intro unwatchably fast after 92f93d1.
void AfroDt30Rewrite(PPCRegister& f) {
  if (!Experimental60() || !REXCVAR_GET(afro_dt30_rewrite)) return;
  f.f64 = double(StepDt());
  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_INFO("afro dt: 1/30 const load -> 1/60 (anim/cutscene present-step scale)");
  }
}
void AfroDt30_f0(PPCRegister& f0) { AfroDt30Rewrite(f0); }
void AfroDt30_f1(PPCRegister& f1) { AfroDt30Rewrite(f1); }
void AfroDt30_f9(PPCRegister& f9) { AfroDt30Rewrite(f9); }
void AfroDt30_f31(PPCRegister& f31) { AfroDt30Rewrite(f31); }

// Ultrawide, Hor+. The game draws 1280x720 (back buffer and effect targets are
// hard-coded) and builds every camera with the 16:9 at 0x828B1404 + 28. The
// runtime renders that picture wider than tall (draw_resolution_scale_x > _y,
// language_picker.cpp) and presents it at afro_aspect (video_mode_width/height),
// so each 16:9 camera has to see more at the sides to match.
// sub_826B10E8 builds a camera's projection at +352 from near +176, far +180,
// width +184 and height +188 (at the near plane), orthographic when +208 is 1.
namespace {
double AspectWiden() {  // > 1 when the picture is wider than 16:9
  const double a = REXCVAR_GET(afro_aspect);
  const double k = a / (16.0 / 9.0);
  return k > 1.001 ? k : 1.0;
}
template <typename M>
float LoadF(M* mem, uint32_t addr) {
  const uint32_t u = rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(addr));
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
template <typename M>
void StoreF(M* mem, uint32_t addr, float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(addr), u);
}
bool IsRatio(float w, float h, double r) {
  return h != 0.f && std::fabs(std::fabs(double(w) / double(h)) - r) < 2e-3 * r;
}
bool Is169(float w, float h) { return IsRatio(w, h, 16.0 / 9.0); }

// Screens the game draws for a 16:9 screen in screen space, which a wider picture
// would stretch: full-screen movies (Bink, 1280x720). While one shows, the cameras
// are not widened and the presenter gets 16:9 back, so it looks as on the
// original picture, with bars at the sides (AspectScreenTick).
// The start-up logos (on black) also keep their original 16:9 framing: from the
// start until the first full-screen movie (the intro, or the title screen's
// background when the logos are skipped).
std::atomic<uint64_t> g_movie_frame{0};  // g_frames + 1 at the last 1280x720 BinkWait
std::atomic<bool> g_aspect_169{true};
}  // namespace

// Widen a 16:9 camera (width +184 = height +188 * aspect), or, while a 16:9
// screen shows, give a camera widened earlier its 16:9 width back (panes and
// cameras can outlive a switch). Both are no-ops on the other shape, so a rebuild
// does not change a camera twice. Returns the new width, 0 when unchanged.
static float AspectCamera(uint32_t cam, double k) {
  auto* mem = rex::system::kernel_memory();
  if (!mem || cam < 0x1000) return 0.f;
  const float w = LoadF(mem, cam + 184), h = LoadF(mem, cam + 188);
  float nw = 0.f;
  if (!g_aspect_169.load(std::memory_order_relaxed)) {
    if (Is169(w, h)) nw = float(double(w) * k);
  } else if (IsRatio(w, h, 16.0 / 9.0 * k)) {
    nw = float(double(w) / k);
  }
  if (nw != 0.f) StoreF(mem, cam + 184, nw);
  return nw;
}

// sub_825B1610 right after XGetVideoMode: the game keeps a 1280x720 (16:9) display,
// whatever video mode the presenter was given for the wide aspect.
void AfroAspectVideoModeHook(PPCRegister& r1) {
  if (AspectWiden() <= 1.0) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(r1.u32 + 80), 1280);
  rex::memory::store_and_swap<uint32_t>(mem->TranslateVirtual(r1.u32 + 84), 720);
}

// Perspective branch (loc_826B1190), before width/height are read: a 16:9 camera
// keeps its height and gets width = height * aspect (AspectCamera). Written to the
// camera, so everything that reads it later (culling included) sees the wider view.
void AfroAspectWidenHook(PPCRegister& r3) {
  const double k = AspectWiden();
  if (k <= 1.0) return;
  const float w = AspectCamera(r3.u32, k);
  static std::atomic<bool> logged{false};
  if (w != 0.f && !logged.exchange(true))
    REXLOG_INFO("afro aspect: perspective camera {:08X} width -> {:.5f} (x{:.4f})", r3.u32, w, k);
}

// Orthographic branch (0x826B10F4), before width/height are read: the same for the
// 2D panes (menus, HUD). Their elements are laid out from the middle, so they stay
// 16:9 in the middle of the wider view, and panes that show a full-screen picture
// (render targets, sized from the camera's width) still fill it.
void AfroAspectOrthoHook(PPCRegister& r3) {
  const double k = AspectWiden();
  if (k <= 1.0) return;
  const float w = AspectCamera(r3.u32, k);
  static std::atomic<bool> logged{false};
  if (w != 0.f && !logged.exchange(true))
    REXLOG_INFO("afro aspect: orthographic camera {:08X} width -> {:.3f} (x{:.4f})", r3.u32, w, k);
}

// BinkWait (sub_82831468) entry, called each frame a movie plays: r3 = the BINK,
// which starts with its width and height. 1280x720 = a full-screen movie (menu and
// skill movies are 640x480 or smaller and sit in the 16:9 panes).
void AfroAspectBinkHook(PPCRegister& r3) {
  if (AspectWiden() <= 1.0 || r3.u32 < 0x1000) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  const uint32_t w = rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(r3.u32));
  const uint32_t h = rex::memory::load_and_swap<uint32_t>(mem->TranslateVirtual(r3.u32 + 4));
  if (w == 1280 && h == 720) g_movie_frame.store(g_frames + 1, std::memory_order_relaxed);
}

// Loading screen text ("Loading", or "Press any button to continue" while the lore
// is held, AfroLoadingTextHook): sub_826B8518 draws it in screen pixels of the
// 1280x720 picture with sub_826B41F0 (f1 = x, f2 = y, r8 = its style from
// sub_825B48C0; +68 and +72 are the x and y scale). On a wider picture that text
// would stretch and sit at the far left; here, before the call, it gets the place
// and width it has in the 16:9 middle. The rest of the loading screen is 3D and panes.
void AfroAspectLoadingTextHook(PPCRegister& r8, PPCRegister& f1) {
  const double k = AspectWiden();
  if (k <= 1.0 || g_aspect_169.load(std::memory_order_relaxed) || r8.u32 < 0x1000) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  const double x = f1.f64;
  f1.f64 = 640.0 + (x - 640.0) / k;
  const float sx = LoadF(mem, r8.u32 + 68);
  StoreF(mem, r8.u32 + 68, float(double(sx) / k));
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true))
    REXLOG_INFO("afro aspect: loading text x {:.1f} -> {:.1f}, x scale {:.3f} -> {:.3f} (y scale {:.3f})",
                x, f1.f64, sx, double(sx) / k, LoadF(mem, r8.u32 + 72));
}

// Asked by the GPU plugin at every swap (patches/rexglue/
// zzzzzzzzzzzzz-afro-aspect-screens.patch, looked up by name): 1 and 16:9 while a
// 16:9 screen shows, else 0 and the video mode's (wide) aspect stays.
extern "C" __declspec(dllexport) int afro_display_aspect(uint32_t* w, uint32_t* h) {
  if (AspectWiden() <= 1.0 || !g_aspect_169.load(std::memory_order_relaxed)) return 0;
  *w = 1280;
  *h = 720;
  return 1;
}

namespace {
// Once per guest frame (AfroSwapHook): a 16:9 screen (start-up logos or a movie)
// stops the widening and the presenter shows the picture at 16:9
// (afro_display_aspect); afterwards the wide picture comes back.
void AspectScreenTick() {
  if (AspectWiden() <= 1.0) return;
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  const uint64_t mf = g_movie_frame.load(std::memory_order_relaxed);
  const bool movie = mf && g_frames + 1 - mf < 4;
  static bool logos = true;  // until the first full-screen movie
  if (movie) logos = false;
  const bool want = logos || movie;
  static bool logged_start = false;
  if (!logged_start) {
    logged_start = true;
    REXLOG_INFO("afro aspect: 16:9 screen (start-up logos)");
  }
  if (want == g_aspect_169.load(std::memory_order_relaxed)) return;
  g_aspect_169.store(want, std::memory_order_relaxed);
  REXLOG_INFO("afro aspect: {} ({})", want ? "16:9 screen" : "wide picture",
              want ? (movie ? "movie" : "start-up logos") : "back");
}

// Host VSync (afro_host_vsync, D3D12 presenter patch zzzzzzzzzzzzzz-afro-host-vsync).
// The presenter presents without tearing and publishes the display (number n of
// \\.\DISPLAYn) and the refreshes per 60 Hz frame when that display runs at a
// multiple of 60 Hz. Then the frame limiter below waits for the display's own
// vertical blanks instead of its own clock, so the two can never drift apart:
// every frame starts right after a refresh and is presented before the next.
// The cvars live in the presenter, so they are read by name.
struct HostVsync {
#ifdef _WIN32
  IDXGIOutput* output = nullptr;
#endif
  int display = 0;
  int multiple = 0;
  double period = 0;  // seconds per refresh
  double measured = 0;  // seconds per refresh, measured from the waits (59.94 Hz shows as 60)
  clk::time_point last_wake{};
  bool given_up = false;
  uint32_t on_time = 0, late = 0, failed = 0;  // frames in the current fps log window
  double work_ms = 0, work_max = 0;  // vertical blank -> next frame end, same window
  clk::time_point floor_start{};  // 10 s window of the late-frame floor
  uint32_t floor_frames = 0, floor_late = 0;
};
HostVsync g_hv;

#ifdef _WIN32
// DXGI output whose device is \\.\DISPLAYn, and its refresh in seconds per frame.
IDXGIOutput* HostVsyncOutput(int number, double& period) {
  using CreateFactory = HRESULT(WINAPI*)(REFIID, void**);
  static CreateFactory create = [] {
    HMODULE dxgi = LoadLibraryW(L"dxgi.dll");
    return dxgi ? reinterpret_cast<CreateFactory>(GetProcAddress(dxgi, "CreateDXGIFactory1"))
                : nullptr;
  }();
  if (!create) return nullptr;
  IDXGIFactory1* factory = nullptr;
  if (FAILED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)))) return nullptr;
  const std::wstring want = L"\\\\.\\DISPLAY" + std::to_wstring(number);
  IDXGIOutput* found = nullptr;
  IDXGIAdapter1* adapter = nullptr;
  for (UINT a = 0; !found && factory->EnumAdapters1(a, &adapter) == S_OK; ++a) {
    IDXGIOutput* output = nullptr;
    for (UINT o = 0; !found && adapter->EnumOutputs(o, &output) == S_OK; ++o) {
      DXGI_OUTPUT_DESC desc;
      if (SUCCEEDED(output->GetDesc(&desc)) && want == desc.DeviceName) {
        DEVMODEW mode = {};
        mode.dmSize = sizeof(mode);
        if (EnumDisplaySettingsW(desc.DeviceName, ENUM_CURRENT_SETTINGS, &mode) &&
            mode.dmDisplayFrequency > 1) {
          period = 1.0 / mode.dmDisplayFrequency;
          found = output;
          continue;
        }
      }
      output->Release();
    }
    adapter->Release();
  }
  factory->Release();
  return found;
}
#endif

// Waits until `frames60` 60 Hz frames' worth of display refreshes have passed
// since the previous frame began (1 at 60 FPS, 2 at 30). Returns the step time
// in seconds (whole refreshes that really passed), or 0 when not syncing: then
// the own frame limiter paces the frame as before.
double HostVsyncWait(int frames60) {
#ifdef _WIN32
  static const bool known = rex::cvar::GetFlagInfo("afro_host_vsync_multiple") != nullptr;
  if (!known) return 0;
  const int multiple = rex::cvar::Query<bool>("afro_host_vsync")
                           ? rex::cvar::Query<int32_t>("afro_host_vsync_multiple") : 0;
  const int display = rex::cvar::Query<int32_t>("afro_host_vsync_display");
  if (multiple != g_hv.multiple || display != g_hv.display) {
    if (g_hv.output) g_hv.output->Release();
    g_hv.output = nullptr;
    g_hv.multiple = multiple;
    g_hv.display = display;
    g_hv.given_up = false;
    g_hv.last_wake = {};
    g_hv.floor_start = {};
    g_hv.floor_frames = g_hv.floor_late = 0;
    if (multiple > 0 && multiple <= 4 && display > 0)
      g_hv.output = HostVsyncOutput(display, g_hv.period);
    if (multiple > 0 && !g_hv.output) {
      g_hv.given_up = true;
      rex::cvar::SetFlagByName("afro_host_vsync", "false");
    }
    g_hv.measured = g_hv.period;
    REXLOG_INFO("afro host vsync: {}",
                multiple <= 0 ? std::string("off, own frame limiter in use")
                : g_hv.output
                    ? fmt::format("frames start on the vertical blank of display {} ({:.0f} "
                                  "Hz, {} refresh(es) per 60 Hz frame)",
                                  display, 1.0 / g_hv.period, multiple)
                    : fmt::format("display {} not found, own frame limiter in use", display));
  }
  if (multiple <= 0 || !g_hv.output || g_hv.given_up) {
    g_hv.last_wake = {};
    return 0;
  }
  const int refreshes = multiple * frames60;
  const bool have_last = g_hv.last_wake.time_since_epoch().count() != 0;
  if (have_last) {
    const double ms =
        std::chrono::duration<double, std::milli>(clk::now() - g_hv.last_wake).count();
    g_hv.work_ms += ms;
    g_hv.work_max = std::max(g_hv.work_max, ms);
  }
  if (!afro::WaitForRefreshes<clk>(g_hv.last_wake, g_hv.period, refreshes,
                                    [] { return SUCCEEDED(g_hv.output->WaitForVBlank()); })) {
    // Re-arming from an empty timestamp on every failure accepted every
    // other frame as a first blank, effectively doubling the frame cap.
    ++g_hv.failed;
    g_hv.given_up = true;
    g_hv.last_wake = {};
    rex::cvar::SetFlagByName("afro_host_vsync", "false");
    REXLOG_WARN("afro host vsync: display wait failed or returned too early, using frame limiter");
    return 0;
  }
  const auto now = clk::now();
  int passed = refreshes;
  if (have_last) {
    passed = std::max<int>(
        1, int(std::lround(std::chrono::duration<double>(now - g_hv.last_wake).count() /
                           g_hv.period)));
  }
  if (have_last) {
    // The real refresh period (a "60 Hz" display may run at 59.94), so game
    // time keeps up with the clock and the audio.
    const double per =
        std::chrono::duration<double>(now - g_hv.last_wake).count() / passed;
    if (per > g_hv.period * 0.97 && per < g_hv.period * 1.03)
      g_hv.measured += (per - g_hv.measured) / 128.0;
  }
  g_hv.last_wake = now;
  if (passed <= refreshes) {
    ++g_hv.on_time;
  } else {
    ++g_hv.late;
  }
  // Floor: when 9 of 10 frames are late for 10 s, syncing costs more than it
  // gives (presents held back somewhere): back to the own frame limiter, so
  // host VSync is never worse than without it.
  if (g_hv.floor_start.time_since_epoch().count() == 0) g_hv.floor_start = now;
  ++g_hv.floor_frames;
  if (passed > refreshes) ++g_hv.floor_late;
  if (now - g_hv.floor_start >= std::chrono::seconds(10)) {
    if (g_hv.floor_frames >= 100 && g_hv.floor_late * 10 >= g_hv.floor_frames * 9) {
      g_hv.given_up = true;
      rex::cvar::SetFlagByName("afro_host_vsync", "false");
      REXLOG_WARN("afro host vsync: {} of {} frames late in the last 10 s, host VSync off, own "
                  "frame limiter back",
                  g_hv.floor_late, g_hv.floor_frames);
    }
    g_hv.floor_start = now;
    g_hv.floor_frames = g_hv.floor_late = 0;
  }
  return passed * g_hv.measured;
#else
  (void)frames60;
  return 0;
#endif
}

// Own frame limiter: the same frame-work figure as host VSync's (end of the
// limiter wait -> the next frame reaches it), so both can be compared.
struct LimiterWork {
  clk::time_point wake{};
  double ms = 0, max = 0;
  uint32_t n = 0;
};
LimiterWork g_lw;

std::string LimiterSuffix() {
  if (!g_lw.n) return {};
  std::string s = fmt::format("  limiter work={:.2f}ms max={:.2f}", g_lw.ms / g_lw.n, g_lw.max);
  g_lw.ms = g_lw.max = 0;
  g_lw.n = 0;
  return s;
}

std::string HostVsyncSuffix() {
  if (!g_hv.on_time && !g_hv.late && !g_hv.failed) return {};
  const uint32_t frames = g_hv.on_time + g_hv.late;
  std::string s = fmt::format(
      "  host_vsync on_time={} late={} failed={} work={:.2f}ms max={:.2f} refresh={:.3f}Hz",
      g_hv.on_time, g_hv.late, g_hv.failed, frames ? g_hv.work_ms / frames : 0.0, g_hv.work_max,
      g_hv.measured > 0 ? 1.0 / g_hv.measured : 0.0);
  g_hv.on_time = g_hv.late = g_hv.failed = 0;
  g_hv.work_ms = g_hv.work_max = 0;
  return s;
}
}  // namespace


// sub_82676300 timeType converter (anim/NTG property eval).
// mode0: *=1/30 (frameIn30hz), mode1: *=1/60, mode2: raw, 3/4: other.
// 7fa0f73 already rewrites mode0's 1/30 load; if intro is STILL fast with that,
// cutscene advance is likely pure frame-index / per-present (not this converter).
void AfroCineTimeConvertHook(PPCRegister& r11, PPCRegister& f31) {
  if (!Experimental60()) return;
  const uint32_t mode = r11.u32;
  if (mode <= 4)
    g_cine_mode_counts[mode].fetch_add(1, std::memory_order_relaxed);
  static std::atomic<int> logged_mask{0};
  const int bit = 1 << (mode <= 4 ? int(mode) : 4);
  int prev = logged_mask.load(std::memory_order_relaxed);
  while ((prev & bit) == 0) {
    if (logged_mask.compare_exchange_weak(prev, prev | bit, std::memory_order_relaxed)) {
      static const char* kModeName[] = {
          "*1/30(frameIn30hz)", "*1/60", "raw", "lookup", "div", "other"};
      const char* name = mode <= 4 ? kModeName[mode] : kModeName[5];
      REXLOG_INFO(
          "afro cine: timeConvert mode={} ({}) in={:.6f} (once-log; counts in afro fps)",
          mode, name, float(f31.f64));
      break;
    }
  }
}

// afro_cine_diag hooks on the two update loops of sub_826864A8, before mtctr:
// r8 = update function, r9/r10 = channel index * 4, f1 = step passed in.
void AfroUpdDiagA(PPCRegister& r8, PPCRegister& r9, PPCRegister& f1) {
  if (REXCVAR_GET(afro_cine_diag)) UpdDiagAdd(r8.u32, r9.u32 >> 2, f1.f64);
}
void AfroUpdDiagB(PPCRegister& r8, PPCRegister& r10, PPCRegister& f1) {
  if (REXCVAR_GET(afro_cine_diag)) UpdDiagAdd(r8.u32, 0x100 | (r10.u32 >> 2), f1.f64);
}

// sub_826B8518 draws the "Loading" text of the loading screen (LOADING0..3, dots
// animated); after 0x826B8674 (mr r9,r3) r9 is the resolved text it draws. While
// the lore is held after the level loaded, show "Press any button to continue".
void AfroLoadingTextHook(PPCRegister& r9) {
  auto* mem = rex::system::kernel_memory();
  if (!mem) return;
  const uint32_t cur = r9.u32;
  static bool logged = false;
  static bool wide = true;
  if (!logged && cur) {
    logged = true;
    const uint8_t* p = mem->TranslateVirtual<uint8_t*>(cur);
    wide = p[0] == 0 && p[1] != 0;
    std::string hex;
    for (int i = 0; i < 24; ++i) hex += fmt::format("{:02X}", p[i]);
    REXLOG_INFO("afro interlude: loading text at {:08X} ({}): {}", cur,
                wide ? "UTF-16" : "8-bit", hex);
  }
  if (!g_lore_hold.load(std::memory_order_relaxed)) return;
  static uint32_t buf = 0;
  static const char16_t* written = nullptr;
  const char16_t* text = LoreContinueText();
  if (!buf) buf = mem->SystemHeapAlloc(256);
  if (!buf) return;
  if (written != text) {
    written = text;
    uint8_t* d = mem->TranslateVirtual<uint8_t*>(buf);
    size_t n = 0;
    if (wide) {
      for (const char16_t* c = text; *c && n + 4 <= 256; ++c, n += 2) {
        d[n] = uint8_t(*c >> 8);
        d[n + 1] = uint8_t(*c);
      }
      d[n] = d[n + 1] = 0;
    } else {
      for (const char16_t* c = text; *c && n + 3 <= 256; ++c) {
        if (*c < 0x80) {
          d[n++] = uint8_t(*c);
        } else {  // UTF-8, two bytes is enough for these texts
          d[n++] = uint8_t(0xC0 | (*c >> 6));
          d[n++] = uint8_t(0x80 | (*c & 0x3F));
        }
      }
      d[n] = 0;
    }
  }
  r9.u64 = buf;
}

namespace afro { void SpawnGuardFrame(); }

void AfroSwapHook(PPCRegister& r31) {
  // In-game options menu: opens on its controller combination, and the game
  // waits here while it is open (afro_menu.cpp).
  afro::MenuGuestFrame();
  InvertTick();
  TickModeOnce();
  FxTick();
  AspectScreenTick();
  PlayerInvulnTick();
  afro::SpawnGuardFrame();
  ForceDevicePresentInterval(r31.u32);
  ForceExperimentalPrimaryDt();
  if (ClampedPresentInterval() == 1) {
    static bool was_cine = false;
    const bool cine = InCutscene();
    if (cine != was_cine) {
      was_cine = cine;
      REXLOG_INFO("afro cutscene: {} -> {} FPS", cine ? "start" : "end",
                  (cine && REXCVAR_GET(afro_cutscene_30)) ? 30 : 60);
    }
  }
  int cap = REXCVAR_GET(afro_fps_cap);
  // Interval 2 (retail, or cutscenes in Experimental 60) normally gets its 30 FPS
  // from the guest vblank timer. With --vsync=false that timer runs at 1 kHz, so
  // hold those frames at 30 here; cutscene timing uses the retail 1/30 step.
  // `vsync` lives in the GPU plugin, so read it by name.
  const bool guest_vsync =
      !rex::cvar::GetFlagInfo("vsync") || rex::cvar::Query<bool>("vsync");
  if (!guest_vsync && EffectiveInterval() >= 2 && (cap <= 0 || cap > 30)) cap = 30;
  // Host VSync: the display's vertical blank paces the 60 FPS option (and its
  // 30 FPS scenes); hv_step is then the exact step time of this frame.
  double hv_step = 0;
  if (!guest_vsync && (cap == 60 || cap == 30)) {
    // Keep a deadline for the very first frame after a failed display wait.
    // Use the current cap, including transitions into and out of 30 FPS scenes.
    if (g_hv.last_wake != clk::time_point{})
      g_next = g_hv.last_wake + std::chrono::duration_cast<clk::duration>(
                                    std::chrono::duration<double>(1.0 / cap));
    hv_step = HostVsyncWait(60 / cap);
    if (hv_step > 0) cap = 0;
  } else {
    g_hv.last_wake = {};
  }
  if (cap > 0) {
    const auto period = std::chrono::duration_cast<clk::duration>(
        std::chrono::duration<double>(1.0 / cap));
    auto now = clk::now();
    if (g_lw.wake.time_since_epoch().count()) {
      const double ms = std::chrono::duration<double, std::milli>(now - g_lw.wake).count();
      g_lw.ms += ms;
      g_lw.max = std::max(g_lw.max, ms);
      ++g_lw.n;
    }
    if (g_next.time_since_epoch().count() == 0 || now - g_next > period * 4) g_next = now;
    while (true) {
      now = clk::now();
      if (now >= g_next) break;
      auto left = g_next - now;
      if (left > std::chrono::microseconds(1500))
        std::this_thread::sleep_for(left - std::chrono::microseconds(1500));
      else
        std::this_thread::yield();
    }
    g_next += period;
    g_lw.wake = clk::now();
  } else {
    g_lw.wake = {};
  }
  std::lock_guard lk(g_mu);
  auto now = clk::now();
  if (g_frames) {
    g_ft_ms = std::chrono::duration<double, std::milli>(now - g_last).count();
    // Step time for the next frame: average of the last 4 present intervals.
    static double ring[4] = {1.0 / 60, 1.0 / 60, 1.0 / 60, 1.0 / 60};
    static int ri = 0;
    // Synced to the display: the refreshes that really passed, not an average.
    ring[ri] = std::clamp(hv_step > 0 ? hv_step : g_ft_ms / 1000.0, 1.0 / 60, 1.0 / 30);
    g_step_dt.store(float(hv_step > 0 ? ring[ri]
                                      : (ring[0] + ring[1] + ring[2] + ring[3]) / 4),
                    std::memory_order_relaxed);
    ri = (ri + 1) & 3;
  }
  g_last = now;
  ++g_frames;
  GlobalsDumpTick(g_frames);
  LoadDiagTick(g_frames);
  InterludeTick();
  if (g_win_frames == 0) g_win_start = now;
  ++g_win_frames;
  double secs = std::chrono::duration<double>(now - g_win_start).count();
  if (secs >= 2.0) {
    g_fps = (g_win_frames - 1) / secs;
    if (REXCVAR_GET(afro_fps_log)) {
      const float dt = ReadGuestFloat(kDtAddr);
      const float dt_m = ReadGuestFloat(kDtMeasuredAddr);
      const float dt_s = ReadGuestFloat(kDtScaleAddr);
      const int seen = g_seen_interval.load(std::memory_order_relaxed);
      const uint64_t m0 = g_cine_mode_counts[0].exchange(0, std::memory_order_relaxed);
      const uint64_t m1 = g_cine_mode_counts[1].exchange(0, std::memory_order_relaxed);
      const uint64_t m2 = g_cine_mode_counts[2].exchange(0, std::memory_order_relaxed);
      const uint64_t m3 = g_cine_mode_counts[3].exchange(0, std::memory_order_relaxed);
      const uint64_t m4 = g_cine_mode_counts[4].exchange(0, std::memory_order_relaxed);
      REXLOG_INFO(
          "afro fps: guest {:.1f} FPS  dt@0x828B1C04={:.6f}s  dt@0x828B1BF0={:.6f}s  "
          "dt@0x828B1C08={:.6f}s  feed={}  present_interval cvar={} seen={}  "
          "tick_mode={}  host_cap={}  cine_modes(2s) 0={} 1={} 2={} 3={} 4={}{}",
          g_fps, dt, dt_m, dt_s,
          Experimental60() ? (REXCVAR_GET(afro_dt_mode) == "fixed60" ? "fixed60" : "dynamic")
                           : "retail",
          REXCVAR_GET(afro_present_interval), seen < 0 ? -1 : seen, TickModeName(), cap,
          m0, m1, m2, m3, m4, InvulnFpsSuffix() + HostVsyncSuffix() + LimiterSuffix());
    }
    if (REXCVAR_GET(afro_cine_diag)) UpdDiagFlush(InCutscene());
    g_win_frames = 0;
  } else if (g_fps == 0 && secs >= 1.0) {
    g_fps = (g_win_frames - 1) / secs;
  }
}

namespace afro {
rex::ui::FrameStats GuestFrameStats() {
  std::lock_guard lk(g_mu);
  rex::ui::FrameStats s;
  s.fps = g_fps;
  s.frame_time_ms = g_ft_ms;
  s.frame_count = g_frames;
  return s;
}
}  // namespace afro
