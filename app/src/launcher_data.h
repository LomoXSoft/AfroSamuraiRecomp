// RecompLauncher's data folder ({data} in recomplauncher.json, passed as
// RECOMPLAUNCHER_DATA): when the launcher starts the game, everything the game
// makes goes there (saves, achievements, shader cache, afro_language.cfg), so
// the launcher can back it up, move it and uninstall it with the game.
// Started any other way (Play.bat, a shortcut) nothing changes: saves stay in
// Documents\afrorecomp and the settings next to the exe.
#pragma once

#include <cstdlib>
#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#endif

namespace afro {

// Empty when the game was not started by RecompLauncher.
inline std::filesystem::path LauncherDataDir() {
#ifdef _WIN32
  // Wide: a game folder may have accents in its path.
  const wchar_t* v = _wgetenv(L"RECOMPLAUNCHER_DATA");
#else
  const char* v = std::getenv("RECOMPLAUNCHER_DATA");
#endif
  if (!v || !*v) return {};
  return std::filesystem::path(v);
}

// afro_language.cfg: in the launcher's data folder, else next to the exe.
inline std::filesystem::path SettingsFilePath() {
  auto data = LauncherDataDir();
  if (!data.empty()) return data / "afro_language.cfg";
#ifdef _WIN32
  wchar_t buf[MAX_PATH];
  DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
  if (n && n < MAX_PATH) return std::filesystem::path(buf).parent_path() / "afro_language.cfg";
#else
  std::error_code ec;
  auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
  if (!ec) return exe.parent_path() / "afro_language.cfg";
#endif
  return "afro_language.cfg";
}

}  // namespace afro
