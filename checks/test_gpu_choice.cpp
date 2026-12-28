// Graphics card choice on PCs with an integrated and a dedicated card.
// Uses the patched ReXGlue header; no game files or second GPU needed.
// clang-cl /std:c++latest /EHsc /I%SDK%\include checks\test_gpu_choice.cpp /link advapi32.lib
#include <rex/ui/afro_gpu_choice.h>

#include <cstdio>
#include <cstdlib>

using namespace rex::ui::afro_gpu;

static void Check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAILED: %s\n", what);
    std::exit(1);
  }
}

int main() {
  const Candidate dedicated{true, false}, integrated{true, true}, broken{false, false};
  Check(DedicatedIndex({}) == -1, "no other card");
  Check(DedicatedIndex({dedicated}) == 0, "one dedicated card");
  Check(DedicatedIndex({integrated}) == -1, "only another integrated card");
  Check(DedicatedIndex({integrated, dedicated}) == 1, "dedicated after integrated");
  Check(DedicatedIndex({broken, dedicated}) == 1, "skip a card that cannot start");
  Check(DedicatedIndex({broken}) == -1, "keep the current card if the other cannot start");
  Check(DedicatedIndex({dedicated, dedicated}) == 0, "Windows' order between dedicated cards");

  Check(ParseWindowsPreference(L"") == 0, "empty entry");
  Check(ParseWindowsPreference(L"GpuPreference=2;") == 2, "high performance");
  Check(ParseWindowsPreference(L"GpuPreference=1") == 1, "no trailing semicolon");
  Check(ParseWindowsPreference(L"SwapEffectUpgradeEnable=1;GpuPreference=1;") == 1,
        "after another setting");
  Check(ParseWindowsPreference(L"SwapEffectUpgradeEnable=1;") == 0, "other setting only");
  Check(ParseWindowsPreference(L"SpecificAdapter=8086&46A3;GpuPreference=1073741824;") ==
            1073741824, "specific card");
  Check(ParseWindowsPreference(L"OldGpuPreference=1;") == 0, "similar name");
  Check(ParseWindowsPreference(L"GpuPreference=;") == 0, "no number");

  Check(PreferenceAllowsDedicated(0) && PreferenceAllowsDedicated(2), "automatic and fast");
  Check(!PreferenceAllowsDedicated(1) && !PreferenceAllowsDedicated(1073741824),
        "the player's own choice");
  Check(MayPreferDedicated(), "this test has no entry in Windows' settings");
  std::puts("GPU choice OK");
}
