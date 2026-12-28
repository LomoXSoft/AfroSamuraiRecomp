"""Run the patched Direct3D 12 card choice against made-up PCs, without a second GPU.

Set AFRO_PATCHED_SDK to the patched ReXGlue source and run it in a developer prompt.
"""
import os
from pathlib import Path
import subprocess
import tempfile

HARNESS = r"""
#include <rex/ui/afro_gpu_choice.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <cstdio>
#include <vector>
#define REXGPU_INFO(...) (void)0
namespace {
#include "choice.inc"

// Stand-ins laid out as COM objects: only the slots the choice calls are filled.
struct Object { void** vtable; int refs = 1; };
struct Card : Object { LUID luid; bool software, starts, integrated; };
struct Device : Object { Card* card; };
struct Factory : Object { std::vector<Card*> fast_first; };
void* device_slots[64]; void* card_slots[64]; void* factory_slots[64];
int devices = 0;
[[noreturn]] void Unexpected() { std::puts("unexpected COM call"); std::exit(2); }
ULONG AddRef(Object* o) { return ++o->refs; }
ULONG Release(Object* o) { return --o->refs; }
HRESULT Desc1(Card* c, DXGI_ADAPTER_DESC1* d) {
  *d = {}; d->AdapterLuid = c->luid;
  d->Flags = c->software ? DXGI_ADAPTER_FLAG_SOFTWARE : 0; return S_OK;
}
HRESULT Feature(Device* d, D3D12_FEATURE f, void* data, UINT) {
  if (f != D3D12_FEATURE_ARCHITECTURE) Unexpected();
  static_cast<D3D12_FEATURE_DATA_ARCHITECTURE*>(data)->UMA = d->card->integrated; return S_OK;
}
HRESULT Query(Factory* f, REFIID, void** out) { AddRef(f); *out = f; return S_OK; }
HRESULT ByPreference(Factory* f, UINT i, DXGI_GPU_PREFERENCE p, REFIID, void** out) {
  if (p != DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE) Unexpected();
  if (i >= f->fast_first.size()) return DXGI_ERROR_NOT_FOUND;
  AddRef(f->fast_first[i]); *out = f->fast_first[i]; return S_OK;
}
HRESULT WINAPI Create(IUnknown* adapter, D3D_FEATURE_LEVEL, REFIID, void** out) {
  Card* c = reinterpret_cast<Card*>(adapter);
  if (!c->starts) return E_FAIL;
  ++devices;
  if (!out) return S_FALSE;
  static Device pool[64]; static int used = 0;
  Device& d = pool[used++ % 64]; d.vtable = device_slots; d.refs = 1; d.card = c;
  *out = &d; return S_OK;
}
Card Make(DWORD id, bool integrated, bool software = false, bool starts = true) {
  Card c; c.vtable = card_slots; c.luid = {id, 0};
  c.integrated = integrated; c.software = software; c.starts = starts; return c;
}
int failures = 0;
void Expect(const char* name, Card* current, std::vector<Card*> order, Card* want, int max_devices) {
  Factory f; f.vtable = factory_slots; f.fast_first = order; devices = 0;
  std::vector<int> before; for (Card* c : order) before.push_back(c->refs);
  Card* got;
  {
    auto r = AfroDedicatedAdapter(Create, reinterpret_cast<IDXGIFactory2*>(&f),
                                  reinterpret_cast<IDXGIAdapter1*>(current));
    got = reinterpret_cast<Card*>(r.Get());
  }
  bool leak = f.refs != 1;
  for (size_t i = 0; i < order.size(); ++i) leak |= order[i]->refs != before[i];
  const bool ok = got == want && !leak && devices <= max_devices;
  std::printf("%s %s (devices %d%s)\n", ok ? "ok  " : "FAIL", name, devices, leak ? ", leak" : "");
  failures += !ok;
}
}  // namespace
int main(int argc, char**) {
  for (auto* t : {device_slots, card_slots, factory_slots}) {
    for (int i = 0; i < 64; ++i) t[i] = (void*)Unexpected;
    t[1] = (void*)AddRef; t[2] = (void*)Release;
  }
  card_slots[10] = (void*)Desc1; device_slots[13] = (void*)Feature;
  factory_slots[0] = (void*)Query; factory_slots[29] = (void*)ByPreference;
  Card igpu = Make(1, true), dgpu = Make(2, false), dgpu2 = Make(3, false);
  Card warp = Make(4, true, true), old = Make(5, false, false, false);
  if (argc > 1) {  // the caller put this program on power saving in Windows' settings
    Expect("power saving keeps the integrated card", &igpu, {&dgpu, &igpu}, nullptr, 1);
    return failures;
  }
  Expect("laptop: integrated first", &igpu, {&dgpu, &igpu, &warp}, &dgpu, 9);
  Expect("laptop: dedicated already first", &dgpu, {&dgpu, &igpu, &warp}, nullptr, 1);
  Expect("one dedicated card", &dgpu, {&dgpu, &warp}, nullptr, 0);
  Expect("one integrated card (Steam Deck)", &igpu, {&igpu, &warp}, nullptr, 0);
  Expect("two dedicated cards keep Windows' order", &dgpu2, {&dgpu, &dgpu2}, nullptr, 1);
  Expect("dedicated card that cannot start", &igpu, {&old, &igpu}, nullptr, 1);
  Expect("falls through to the next dedicated card", &igpu, {&old, &dgpu, &igpu}, &dgpu, 9);
  return failures;
}
"""

ENTRY = r"HKCU\Software\Microsoft\DirectX\UserGpuPreferences"
sdk = Path(os.environ["AFRO_PATCHED_SDK"])
source = (sdk / "src/ui/d3d12/d3d12_provider.cpp").read_text(encoding="utf-8")
start = source.index("// afro: a GPU that shares the system memory")
code = source[start:source.index("}  // namespace\n", start)]

with tempfile.TemporaryDirectory() as tmp:
    tmp = Path(tmp)
    (tmp / "choice.inc").write_text(code, encoding="utf-8")
    (tmp / "test.cpp").write_text(HARNESS, encoding="utf-8")
    exe = tmp / "test_gpu_choice_run.exe"
    rules = tmp / "rules.exe"
    here = Path(__file__).resolve().parent
    for src, out in ((tmp / "test.cpp", exe), (here / "test_gpu_choice.cpp", rules)):
        subprocess.run(["clang-cl", "/nologo", "/std:c++latest", "/EHsc", f"/I{sdk / 'include'}",
                        str(src), f"/Fe{out}", f"/Fo{out.with_suffix('.obj')}",
                        "/link", "advapi32.lib"],
                       check=True)
    subprocess.run([str(rules)], check=True)
    subprocess.run([str(exe)], check=True)
    # Same program with a power saving entry of its own, removed afterwards.
    name = str(exe.resolve())
    subprocess.run(["reg", "add", ENTRY, "/v", name, "/d", "GpuPreference=1;", "/f"],
                   check=True, stdout=subprocess.DEVNULL)
    try:
        subprocess.run([str(exe), "power-saving"], check=True)
    finally:
        subprocess.run(["reg", "delete", ENTRY, "/v", name, "/f"],
                       check=True, stdout=subprocess.DEVNULL)
print("GPU CHOICE OK")
