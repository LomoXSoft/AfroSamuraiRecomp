// afrorecomp - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#include <array>
#include <cstdio>
#include <filesystem>
#include <system_error>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#ifdef AFRO_WINDOWS_VULKAN
#include <rex/system/gpu_plugin.h>
#endif

#include <functional>

#include <rex/ui/keybinds.h>

#include "afro_menu.h"
#include "language_picker.h"
#include "frame_pacing.h"
#include "launcher_data.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#ifndef AFRO_VERSION
#define AFRO_VERSION "dev"
#endif

class AfrorecompApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<AfrorecompApp>(new AfrorecompApp(ctx, "afrorecomp",
        PPCImageConfig));
  }

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  void OnPreSetup(rex::RuntimeConfig& config) override {
    afro::ApplyStartupLanguage();
    // Without --gpu_plugin the runtime runs with no GPU emulation and the
    // window stays black. Play.bat and RecompLauncher pass it; a shortcut to
    // the exe or a double-click does not, so load the plugin here too.
    if (config.gpu_plugin.empty()) {
      config.gpu_plugin = "xenos";
      REXLOG_INFO("afro: no --gpu_plugin given, using xenos");
    }
#ifdef AFRO_WINDOWS_VULKAN
    if (!config.graphics && config.gpu_plugin == "xenos") {
      const auto gpu = rex::cvar::GetFlagByName("gpu");
      if (gpu == "vulkan") {
        // SetupPresentation is idempotent. Try before ReXApp creates the
        // window or attaches the guest so a failed provider can be discarded.
        auto vk = rex::system::LoadGpuPlugin(config.gpu_plugin, "vulkan");
        if (vk && XSUCCEEDED(vk->SetupPresentation(&app_context()))) {
          config.graphics = std::move(vk);
          REXLOG_INFO("afro: graphics API Vulkan (experimental)");
          return;
        }
        REXLOG_WARN("afro: Vulkan initialization failed, falling back to Direct3D 12");
      } else if (gpu != "d3d12") {
        REXLOG_WARN("afro: unknown GPU backend '{}', using Direct3D 12", gpu);
      }
      // Leave graphics empty for ReXApp's usual D3D12-first plugin loading.
      REXLOG_INFO("afro: graphics API Direct3D 12");
    }
#endif
  }
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostLoadXexImage() override {}
  // void OnPostSetup() override {}
  void OnConfigureFonts(ImFontAtlas* atlas) override { afro::MenuAddFonts(atlas); }
  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {
    // In-game options menu: F1, or hold both stick clicks (afro_menu.cpp).
    afro::MenuInit(
        drawer, immediate_drawer(),
        [this](std::function<void()> f) { app_context().CallInUIThreadDeferred(std::move(f)); },
        [this] { return runtime(); });
    rex::ui::RegisterBind("bind_afro_menu", "F1", "Options menu", [] { afro::MenuToggle(); });
    if (window()) window()->SetTitle("afrorecomp_v" AFRO_VERSION);
    SetGuestFrameStats(afro::GuestFrameStats);  // F3 overlay
#ifdef _WIN32
    // Title bar / taskbar icon from the exe's icon resource (id 1).
    HICON big = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON),
        GetSystemMetrics(SM_CYICON), 0));
    HICON small_ = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON), 0));
    if (big || small_) {
      EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM p) -> BOOL {
        auto* icons = reinterpret_cast<HICON*>(p);
        if (icons[0]) SendMessageW(w, WM_SETICON, ICON_BIG, (LPARAM)icons[0]);
        if (icons[1]) SendMessageW(w, WM_SETICON, ICON_SMALL, (LPARAM)icons[1]);
        return TRUE;
      }, reinterpret_cast<LPARAM>(std::array<HICON, 2>{big, small_}.data()));
    }
#endif
  }
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  // std::unique_ptr<rex::ui::AchievementNotificationDialog>
  // CreateAchievementNotificationDialog() override;
  void OnShutdown() override { afro::MenuShutdown(); }

  // A setup install keeps the disc files in <root>\gamedata and the log in
  // <root>\afro.log, beside <root>\game\afrorecomp.exe. Play.bat passes both;
  // without them (RecompLauncher, a shortcut to the exe) use the same places.
  // --game_data_root and --log_file still win.
  // Started by RecompLauncher (RECOMPLAUNCHER_DATA set): saves, achievements
  // and the shader cache go in its data folder ({data}, {data}\cache) instead
  // of Documents/afrorecomp. --user_data_root and --cache_root still win.
  void OnConfigurePaths(rex::PathConfig& paths) override {
    if (paths.game_data_root.empty()) {
      const auto data = SetupRoot() / "gamedata";
      std::error_code ec;
      if (std::filesystem::is_directory(data / "xbox2", ec)) paths.game_data_root = data;
    }
    const auto launcher = afro::LauncherDataDir();
    if (!launcher.empty()) {
      if (rex::cvar::GetFlagByName("user_data_root").empty()) paths.user_data_root = launcher;
      if (rex::cvar::GetFlagByName("cache_root").empty()) paths.cache_root = launcher / "cache";
      // stderr like the other [afro] lines: the log file is not open yet here.
      std::fprintf(stderr, "[afro] RecompLauncher data folder: saves %s, cache %s\n",
                   rex::path_to_utf8(paths.user_data_root).c_str(),
                   rex::path_to_utf8(paths.cache_root).c_str());
    }
  }
  void OnConfigureLogging(rex::LogConfig& config) override {
    std::error_code ec;
    if (config.log_file.empty() && std::filesystem::is_directory(SetupRoot() / "gamedata", ec))
      config.log_file = SetupRoot() / "afro.log";
  }

 private:
  static std::filesystem::path SetupRoot() {
    return rex::filesystem::GetExecutableFolder().parent_path();
  }
};
