// In-game options menu. See afro_menu.h.
//
// Drawn with ReXGlue's ImGui drawer over the paused game: the guest's present
// hook (MenuGuestFrame) waits while the menu is open, so the game stops on its
// last frame. Settings are the launcher's (afro_language.cfg, same keys); each
// change is saved at once and, where the runtime reads it live, applied at once.
// Navigation uses the game's own pad state (rexruntime's afro_pad_buttons), so the
// keyboard works through its bindings (arrows, Space, E...) and every controller
// through its remap.
//
// Two tabs, switched with LB / RB: Options and Achievements. The Achievements
// tab shows the runtime's achievement list (the
// game's own names, descriptions and icons, unlocks from
// Documents\afrorecomp\achievements): the same data as the runtime's F7 list,
// reachable with a controller. It only reads; unlocking stays with the game.

#include "afro_menu.h"
#include "host_vsync.h"
#include "frame_rate.h"
#include "upscale.h"
#include "launcher_data.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <imgui.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/achievement_manager.h>
#include <rex/system/kernel_state.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/immediate_drawer.h>
#include <rex/ui/overlay/achievement_icon_cache.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")
#endif

REXCVAR_DEFINE_BOOL(afro_options_hint, true, "Afro",
                    "Show how to open the in-game options for a few seconds at start-up");

namespace afro {
namespace {

using clk = std::chrono::steady_clock;

// ------------------------------------------------------------ runtime helpers
// Plain C exports of rexruntime (patches/rexglue/zzzzzzzzzz-afro-interlude.patch),
// looked up at run time: the setup links against the prebuilt SDK.
struct Rt {
  uint32_t (*pad_buttons)(uint32_t) = nullptr;
  void (*ui_input_block)(int) = nullptr;
};
const Rt& R() {
  static const Rt rt = [] {
    Rt r;
#ifdef _WIN32
    if (HMODULE m = GetModuleHandleW(L"rexruntime.dll")) {
      r.pad_buttons = reinterpret_cast<uint32_t (*)(uint32_t)>(GetProcAddress(m, "afro_pad_buttons"));
      r.ui_input_block = reinterpret_cast<void (*)(int)>(GetProcAddress(m, "afro_ui_input_block"));
    }
#endif
    if (!r.pad_buttons) REXLOG_WARN("afro menu: rexruntime.dll lacks afro_pad_buttons; keyboard only");
    return r;
  }();
  return rt;
}
uint32_t PadButtons() {
  if (!R().pad_buttons) return 0;
  uint32_t b = 0;
  for (uint32_t u = 0; u < 4; ++u) b |= R().pad_buttons(u);
  return b;
}
void BlockGuestInput(bool on) {
  if (R().ui_input_block) R().ui_input_block(on ? 1 : 0);
}

constexpr uint32_t kUp = 0x0001, kDown = 0x0002, kLeft = 0x0004, kRight = 0x0008,
                   kStart = 0x0010, kBack = 0x0020, kL3 = 0x0040, kR3 = 0x0080, kLB = 0x0100,
                   kRB = 0x0200, kA = 0x1000, kB = 0x2000;

// ---------------------------------------------------------------- config file
// Same file as the language picker: next to the exe, or in RecompLauncher's
// data folder when it started the game.
std::filesystem::path CfgPath() { return afro::SettingsFilePath(); }
std::vector<std::string> ReadCfg() {
  std::vector<std::string> lines;
  std::ifstream in(CfgPath());
  std::string l;
  while (std::getline(in, l)) {
    // "key = value" (RecompLauncher) reads and is written back as "key=value".
    lines.push_back(afro::NormalizeCfgLine(l));
  }
  return lines;
}
std::string CfgGet(const std::vector<std::string>& lines, const std::string& key) {
  for (const auto& l : lines)
    if (l.size() > key.size() && l.compare(0, key.size(), key) == 0 && l[key.size()] == '=')
      return l.substr(key.size() + 1);
  return {};
}
void CfgSet(const std::vector<std::pair<std::string, std::string>>& kv) {
  auto lines = ReadCfg();
  for (const auto& [k, v] : kv) {
    bool found = false;
    for (auto& l : lines)
      if (l.size() > k.size() && l.compare(0, k.size(), k) == 0 && l[k.size()] == '=') {
        l = k + "=" + v;
        found = true;
      }
    if (!found) lines.push_back(k + "=" + v);
  }
  std::ofstream out(CfgPath(), std::ios::trunc);
  for (const auto& l : lines) out << l << "\n";
}
void SetCvar(const char* name, const std::string& value) {
  if (!rex::cvar::SetFlagByName(name, value)) REXLOG_WARN("afro menu: cannot set {}={}", name, value);
}

void ApplyVsync(int mode) {
  SetCvar("vsync", mode == kGuestVsync ? "true" : "false");
  SetCvar("afro_host_vsync", mode == kHostVsync ? "true" : "false");
}

// --------------------------------------------------------------------- texts
// Game language from user_language: 1 en, 5 es, 4 fr, 6 it.
int Lang() {
  switch (std::atoi(rex::cvar::GetFlagByName("user_language").c_str())) {
    case 5: return 1;
    case 4: return 2;
    case 6: return 3;
    default: return 0;
  }
}
using T4 = const char* const[4];
const char* Tr(const char* const* t) { return t[Lang()]; }

T4 kTitle = {"OPTIONS", "OPCIONES", "OPTIONS", "OPZIONI"};
T4 kGfx = {"GRAPHICS", "GR\xC3\x81" "FICOS", "GRAPHISMES", "GRAFICA"};
T4 kPlay = {"GAMEPLAY", "JUEGO", "JEU", "GIOCO"};
T4 kCtl = {"CONTROLS", "CONTROLES", "CONTR\xC3\x94LES", "CONTROLLI"};
T4 kExp = {"EXPERIMENTAL", "EXPERIMENTAL", "EXP\xC3\x89RIMENTAL", "SPERIMENTALE"};
T4 kRestart = {"after restart", "al reiniciar", "au red\xC3\xA9marrage", "al riavvio"};
T4 kResume = {"Back to the game", "Volver al juego", "Retour au jeu", "Torna al gioco"};
T4 kHintChange = {"Change", "Cambiar", "Changer", "Cambia"};
T4 kHintSelect = {"Select", "Seleccionar", "S\xC3\xA9lectionner", "Seleziona"};
T4 kHintBack = {"Back to the game", "Volver al juego", "Retour au jeu", "Torna al gioco"};
T4 kHintKeys = {"Key bindings: launcher (hold Shift at start)",
                "Asignar teclas: en el lanzador (Mayus al iniciar)",
                "Touches : dans le lanceur (Maj au d\xC3\xA9marrage)",
                "Assegna tasti: nel launcher (Maiusc all'avvio)"};
// Start-up hint: "Hold [LS] + [RS] or [F1]  Options" / "[F1]  Options".
T4 kStartHold = {"Hold", "Mant\xC3\xA9n", "Maintiens", "Tieni premuto"};
T4 kStartOptions = {"Options", "Opciones", "Options", "Opzioni"};
T4 kStartOr = {"or", "o", "ou", "o"};
// Achievements tab.
T4 kAchTitle = {"ACHIEVEMENTS", "LOGROS", "SUCC\xC3\x88S", "OBIETTIVI"};
T4 kAchUnlocked = {"unlocked", "desbloqueados", "d\xC3\xA9" "bloqu\xC3\xA9s", "sbloccati"};
T4 kAchNone = {"The achievement list is not loaded yet.", "La lista de logros a\xC3\xBAn no est\xC3\xA1 cargada.",
               "La liste des succ\xC3\xA8s n'est pas encore charg\xC3\xA9" "e.",
               "L'elenco degli obiettivi non \xC3\xA8 ancora caricato."};
T4 kAchLocal = {"Saved on this PC, not on Xbox Live", "Se guardan en este PC, no en Xbox Live",
                "Enregistr\xC3\xA9s sur ce PC, pas sur Xbox Live", "Salvati su questo PC, non su Xbox Live"};
T4 kHintReturn = {"Back", "Volver", "Retour", "Indietro"};

// ---------------------------------------------------------------------- items
struct Choice {
  const char* label[4];
  std::vector<std::pair<std::string, std::string>> cfg;  // keys this choice writes
};
struct Item {
  enum Kind { kHeader, kChoice, kSlider, kResume } kind;
  const char* const* label;  // T4
  std::vector<Choice> choices;
  std::vector<std::pair<std::string, std::string>> defaults;  // when the cfg lacks a key
  bool restart = false;
  // slider
  std::string key;
  int lo = 0, hi = 0, step = 1, def = 0, scale = 1;
  const char* unit = "";
  std::function<void(int)> apply;  // choice index or slider value
};

std::vector<Item> MakeItems() {
  std::vector<Item> v;
  auto header = [&](T4& l) { Item i{Item::kHeader, l}; v.push_back(i); };
  auto choice = [&](T4& l, std::vector<Choice> c, std::vector<std::pair<std::string, std::string>> d,
                    std::function<void(int)> apply, bool restart = false) {
    Item i{Item::kChoice, l};
    i.choices = std::move(c);
    i.defaults = std::move(d);
    i.apply = std::move(apply);
    i.restart = restart;
    v.push_back(std::move(i));
  };
  auto slider_fn = [&](T4& l, const char* key, int lo, int hi, int step, int def, int scale,
                       const char* unit, std::function<void(int)> apply) {
    Item i{Item::kSlider, l};
    i.key = key;
    i.lo = lo, i.hi = hi, i.step = step, i.def = def, i.scale = scale, i.unit = unit;
    i.apply = std::move(apply);
    v.push_back(std::move(i));
  };
  auto slider = [&](T4& l, const char* key, int lo, int hi, int step, int def, int scale,
                    const char* unit, const char* cvar) {
    slider_fn(l, key, lo, hi, step, def, scale, unit, [cvar, scale](int val) {
      char b[32];
      if (scale == 100) std::snprintf(b, sizeof(b), "%d.%02d", val / 100, val % 100);
      else std::snprintf(b, sizeof(b), "%d", val);
      SetCvar(cvar, b);
    });
  };
  static T4 lDisplay = {"Display", "Pantalla", "Affichage", "Schermo"};
  static T4 lFps = {"Frame rate", "Fotogramas", "Images/s", "Fotogrammi"};
  static T4 lVsync = {"VSync", "VSync", "VSync", "VSync"};
  static T4 lScale = {"Internal resolution", "Resoluci\xC3\xB3n interna", "R\xC3\xA9solution interne",
                      "Risoluzione interna"};
  static T4 lAspect = {"Aspect ratio", "Relaci\xC3\xB3n de aspecto", "Format d'image",
                       "Proporzioni"};
  static T4 lUpscale = {"Upscaling", "Escalado", "Mise \xC3\xA0 l'\xC3\xA9" "chelle",
                        "Ridimensionamento"};
  static T4 lFsrSharp = {"FSR sharpness", "Nitidez de FSR", "Nettet\xC3\xA9 FSR", "Nitidezza FSR"};
  static T4 lCasSharp = {"CAS sharpness", "Nitidez de CAS", "Nettet\xC3\xA9 CAS", "Nitidezza CAS"};
  static T4 lFxaa = {"Anti-aliasing", "Antialiasing", "Anticr\xC3\xA9nelage", "Antialiasing"};
  static T4 lDiff = {"Difficulty", "Dificultad", "Difficult\xC3\xA9", "Difficolt\xC3\xA0"};
  static T4 lLore = {"Loading screens", "Pantallas de carga", "\xC3\x89" "crans de chargement",
                     "Schermate di caricamento"};
  static T4 lLang = {"Language", "Idioma", "Langue", "Lingua"};
  static T4 lCtl = {"Control", "Control", "Contr\xC3\xB4le", "Controllo"};
  static T4 lCamX = {"Camera X axis", "Eje X de la c\xC3\xA1mara", "Axe X de la cam\xC3\xA9ra",
                     "Asse X della telecamera"};
  static T4 lCamY = {"Camera Y axis", "Eje Y de la c\xC3\xA1mara", "Axe Y de la cam\xC3\xA9ra",
                     "Asse Y della telecamera"};
  static T4 lSens = {"Mouse sensitivity", "Sensibilidad del rat\xC3\xB3n", "Sensibilit\xC3\xA9 souris",
                     "Sensibilit\xC3\xA0 mouse"};
  static T4 lDz = {"Mouse dead zone", "Zona muerta del rat\xC3\xB3n", "Zone morte souris",
                   "Zona morta mouse"};
  static T4 lSmooth = {"Mouse smoothing", "Suavizado del rat\xC3\xB3n", "Lissage souris",
                       "Fluidit\xC3\xA0 mouse"};
  static T4 lSepia = {"Sepia filter", "Filtro sepia", "Filtre s\xC3\xA9pia", "Filtro seppia"};
  static T4 lBlood = {"Blood effect", "Efecto de sangre", "Effet de sang", "Effetto sangue"};
  static T4 lDof = {"Depth of field", "Profundidad de campo", "Profondeur de champ",
                    "Profondit\xC3\xA0 di campo"};
  static T4 lBloom = {"Bloom", "Resplandor", "Halo lumineux", "Bagliore"};
  static T4 lFocus = {"Focus effect", "Efecto de concentraci\xC3\xB3n", "Effet de concentration",
                      "Effetto concentrazione"};
  const Choice on = {{"On", "S\xC3\xAD", "Oui", "S\xC3\xAC"}, {}};
  const Choice off = {{"Off", "No", "Non", "No"}, {}};
  auto onoff = [&](const char* key, const char* on_v, const char* off_v) {
    Choice a = on, b = off;
    a.cfg = {{key, on_v}};
    b.cfg = {{key, off_v}};
    return std::vector<Choice>{a, b};
  };
  auto fx = [](const char* cvar) {
    return [cvar](int i) { SetCvar(cvar, i == 0 ? "true" : "false"); };
  };

  header(kGfx);
  choice(lDisplay,
         {{{"Borderless fullscreen", "Pantalla completa sin bordes", "Plein \xC3\xA9" "cran sans bordure",
            "Schermo intero senza bordi"},
           {{"window", "0"}, {"exclusive", "0"}}},
          {{"Window", "Ventana", "Fen\xC3\xAAtre", "Finestra"}, {{"window", "1"}, {"exclusive", "0"}}},
          {{"Exclusive fullscreen", "Pantalla completa exclusiva", "Plein \xC3\xA9" "cran exclusif",
            "Schermo intero esclusivo"},
           {{"window", "0"}, {"exclusive", "1"}}}},
         {{"window", "0"}, {"exclusive", "0"}}, [](int i) {
           SetCvar("fullscreen_exclusive", i == 2 ? "true" : "false");
           SetCvar("fullscreen", i == 1 ? "false" : "true");
         });
  choice(lFps,
         {{{"30 (original)", "30 (original)", "30 (original)", "30 (originale)"}, {{"fps", "0"}}},
          {{"60", "60", "60", "60"}, {{"fps", "60"}}},
          {{"120 (experimental)", "120 (experimental)", "120 (exp\xC3\xA9rimental)",
            "120 (sperimentale)"}, {{"fps", "120"}}}},
         {{"fps", "0"}}, [](int i) {
           SetCvar("afro_present_interval", i ? "1" : "2");
           SetCvar("afro_fps_cap", std::to_string(kFrameRates[i]));
           const auto mode = VsyncForFrameRate(ReadVsync(CfgGet(ReadCfg(), "vsync")), i != 0);
           CfgSet({{"vsync", std::to_string(mode)}});
           ApplyVsync(mode);
         });
  auto sync_modes = onoff("vsync", "0", "1");
  sync_modes.push_back({{"Host VSync", "Host VSync", "Host VSync", "Host VSync"}, {{"vsync", "2"}}});
  choice(lVsync, std::move(sync_modes), {{"vsync", "0"}}, ApplyVsync);
  choice(lScale,
         {{{"1x (720p)", "1x (720p)", "1x (720p)", "1x (720p)"}, {{"scale", "1"}}},
          {{"2x (1440p)", "2x (1440p)", "2x (1440p)", "2x (1440p)"}, {{"scale", "2"}}},
          {{"3x (2160p)", "3x (2160p)", "3x (2160p)", "3x (2160p)"}, {{"scale", "3"}}}},
         {{"scale", "1"}}, nullptr, true);
  // Aspect ratio (ultrawide, Hor+; aspect.h): the picture's size and cameras are
  // set when the game starts.
  choice(lAspect,
         {{{"16:9 (original)", "16:9 (original)", "16:9 (original)", "16:9 (originale)"},
           {{"aspect", "0"}}},
          {{"21:9", "21:9", "21:9", "21:9"}, {{"aspect", "1"}}},
          {{"32:9", "32:9", "32:9", "32:9"}, {{"aspect", "2"}}},
          {{"Auto (screen)", "Autom\xC3\xA1tica (pantalla)", "Auto (\xC3\xA9" "cran)",
            "Automatico (schermo)"},
           {{"aspect", "3"}}}},
         {{"aspect", "0"}}, nullptr, true);
  // Upscaling: the presenter's present_effect, applied at once (the runtime
  // reloads it when the cvar changes). FSR only upscales when the window is
  // larger than the game's picture; at the same size it sharpens.
  choice(lUpscale,
         {{{"Bilinear (original)", "Bilineal (original)", "Bilin\xC3\xA9" "aire (original)",
            "Bilineare (originale)"},
           {{"upscale", "0"}}},
          {{"AMD FSR 1", "AMD FSR 1", "AMD FSR 1", "AMD FSR 1"}, {{"upscale", "1"}}},
          {{"AMD CAS", "AMD CAS", "AMD CAS", "AMD CAS"}, {{"upscale", "2"}}}},
         {{"upscale", "0"}}, [](int i) { SetCvar("present_effect", upscale::Effect(i)); });
  slider_fn(lFsrSharp, "fsr_sharpness", upscale::kSharpLo, upscale::kSharpHi, upscale::kSharpStep,
            upscale::kSharpDefault, 1, "%", [](int val) {
              SetCvar("present_fsr_sharpness_reduction", upscale::SharpnessReduction(val));
            });
  slider_fn(lCasSharp, "cas_sharpness", upscale::kCasLo, upscale::kCasHi, upscale::kCasStep,
            upscale::kCasDefault, 1, "%", [](int val) {
              SetCvar("present_cas_additional_sharpness", upscale::CasSharpness(val));
            });
  // FXAA: the GPU plugin's swap_post_effect. It changes from the next game frame,
  // so it shows once the menu is closed (the game is paused while it is open).
  choice(lFxaa,
         {{{"Off", "No", "Non", "No"}, {{"fxaa", "0"}}},
          {{"FXAA", "FXAA", "FXAA", "FXAA"}, {{"fxaa", "1"}}},
          {{"FXAA (extreme)", "FXAA (extremo)", "FXAA (extr\xC3\xAAme)", "FXAA (estremo)"},
           {{"fxaa", "2"}}}},
         {{"fxaa", "0"}}, [](int i) { SetCvar("swap_post_effect", upscale::PostEffect(i)); });

  header(kPlay);
  choice(lDiff,
         {{{"Normal", "Normal", "Normal", "Normale"}, {{"difficulty", "0"}}},
          {{"Game Journalist", "Periodista de videojuegos", "Journaliste jeu vid\xC3\xA9o",
            "Giornalista di videogiochi"},
           {{"difficulty", "1"}}}},
         {{"difficulty", "0"}}, [](int i) { SetCvar("afro_player_invuln", i == 1 ? "true" : "false"); });
  choice(lLore,
         {{{"Full lore", "Historia completa", "Histoire compl\xC3\xA8te", "Storia completa"}, {{"lore", "0"}}},
          {{"Fast", "R\xC3\xA1pidas", "Rapides", "Veloci"}, {{"lore", "1"}}}},
         {{"lore", "0"}}, [](int i) { SetCvar("afro_interlude_full", i == 0 ? "true" : "false"); });
  choice(lLang,
         {{{"English", "English", "English", "English"}, {{"language", "1"}}},
          {{"Espa\xC3\xB1ol", "Espa\xC3\xB1ol", "Espa\xC3\xB1ol", "Espa\xC3\xB1ol"}, {{"language", "5"}}},
          {{"Fran\xC3\xA7" "ais", "Fran\xC3\xA7" "ais", "Fran\xC3\xA7" "ais", "Fran\xC3\xA7" "ais"}, {{"language", "4"}}},
          {{"Italiano", "Italiano", "Italiano", "Italiano"}, {{"language", "6"}}}},
         {{"language", "1"}}, nullptr, true);

  header(kCtl);
  choice(lCtl,
         {{{"Auto", "Auto", "Auto", "Auto"}, {{"control", "0"}}},
          {{"Controller", "Mando", "Manette", "Controller"}, {{"control", "1"}}},
          {{"Keyboard", "Teclado", "Clavier", "Tastiera"}, {{"control", "2"}}}},
         {{"control", "0"}}, nullptr, true);
  // Camera invert: the game's own Options -> Camera setting (frame_pacing.cpp
  // keeps it in step with the game and its save).
  auto axis = [&](T4& l, const char* key, const char* cvar) {
    choice(l,
           {{{"Default", "Normal", "Normal", "Normale"}, {{key, "0"}}},
            {{"Invert", "Invertido", "Invers\xC3\xA9", "Invertito"}, {{key, "1"}}}},
           {{key, "0"}}, [cvar](int i) { SetCvar(cvar, i == 1 ? "1" : "0"); });
  };
  axis(lCamX, "invert_x", "afro_invert_x");
  axis(lCamY, "invert_y", "afro_invert_y");
  slider(lSens, "mouse_sensitivity", 10, 500, 5, 200, 100, "", "mnk_sensitivity");
  slider(lDz, "mouse_deadzone", 0, 80, 1, 55, 100, "", "afro_mouse_deadzone");
  slider(lSmooth, "mouse_smoothing_ms", 1, 50, 1, 5, 1, " ms", "afro_mouse_window_ms");

  header(kExp);
  choice(lSepia, onoff("sepia", "0", "1"), {{"sepia", "0"}}, fx("afro_fx_sepia"));
  choice(lBlood, onoff("fx_blood", "0", "1"), {{"fx_blood", "0"}}, fx("afro_fx_blood"));
  choice(lDof, onoff("fx_dof", "0", "1"), {{"fx_dof", "0"}}, fx("afro_fx_dof"));
  choice(lBloom, onoff("fx_bloom", "0", "1"), {{"fx_bloom", "0"}}, fx("afro_fx_bloom"));
  choice(lFocus, onoff("fx_focus", "0", "1"), {{"fx_focus", "0"}}, fx("afro_fx_focus"));

  Item resume{Item::kResume, kResume};
  v.push_back(resume);
  return v;
}

// -------------------------------------------------------------------- drawing
ImFont* g_font_title = nullptr;
ImFont* g_font_item = nullptr;
ImFont* g_font_small = nullptr;

const ImU32 kRed = IM_COL32(200, 22, 26, 255);
const ImU32 kRedDark = IM_COL32(110, 6, 10, 255);
const ImU32 kWhite = IM_COL32(242, 238, 232, 255);
const ImU32 kGrey = IM_COL32(150, 146, 140, 255);
const ImU32 kDim = IM_COL32(100, 96, 92, 255);

// An ink brush stroke from a to b (deterministic for a given seed): one smooth
// polygon whose edges wander slowly (interpolated noise), loaded at the start and
// thinning out to a dry, split tail, plus a few bristle streaks past its edges.
void Brush(ImDrawList* dl, ImVec2 a, ImVec2 b, float w, ImU32 col, unsigned seed) {
  auto rnd = [&seed]() {
    seed = seed * 1103515245u + 12345u;
    return float((seed >> 16) & 0x7fff) / 32767.0f;
  };
  const float dx = b.x - a.x, dy = b.y - a.y;
  const float len = std::sqrt(dx * dx + dy * dy);
  if (len < 1) return;
  const float nx = -dy / len, ny = dx / len;
  // Low-frequency noise: 9 control values per edge, smoothly interpolated.
  float kl[9], kr[9];
  for (int k = 0; k < 9; ++k) kl[k] = rnd() - 0.5f, kr[k] = rnd() - 0.5f;
  auto noise = [](const float* kv, float t) {
    const float x = t * 8.0f;
    const int i = std::min(7, int(x));
    const float f = x - i, sm = f * f * (3 - 2 * f);
    return kv[i] + (kv[i + 1] - kv[i]) * sm;
  };
  const int n = 48;
  std::vector<ImVec2> pts;
  pts.reserve(2 * (n + 1));
  auto half_at = [&](float t) {
    // Blunt, loaded start; long tapering tail.
    const float start = std::min(1.0f, t / 0.06f);
    const float tail = std::pow(std::max(0.0f, 1.0f - std::max(0.0f, t - 0.55f) / 0.45f), 0.7f);
    return w * 0.5f * std::sqrt(start) * (0.25f + 0.75f * tail);
  };
  for (int i = 0; i <= n; ++i) {
    const float t = float(i) / n;
    const float h = half_at(t) * (1.0f + 0.22f * noise(kl, t));
    pts.push_back({a.x + dx * t + nx * h, a.y + dy * t + ny * h});
  }
  for (int i = n; i >= 0; --i) {
    const float t = float(i) / n;
    const float h = half_at(t) * (1.0f + 0.22f * noise(kr, t));
    pts.push_back({a.x + dx * t - nx * h, a.y + dy * t - ny * h});
  }
  dl->AddConcavePolyFilled(pts.data(), int(pts.size()), col);
  // Dry bristles: thin streaks running out of the tail and along the edges.
  for (int k = 0; k < 7; ++k) {
    const float off = (rnd() - 0.5f) * 0.9f;
    const float t0 = 0.35f + rnd() * 0.4f, t1 = std::min(1.04f, t0 + 0.25f + rnd() * 0.35f);
    const float h0 = half_at(t0) * 2 * off, h1 = half_at(std::min(1.0f, t1)) * 2 * off;
    dl->AddLine({a.x + dx * t0 + nx * h0, a.y + dy * t0 + ny * h0},
                {a.x + dx * t1 + nx * h1, a.y + dy * t1 + ny * h1}, col,
                std::max(1.0f, w * (0.03f + 0.04f * rnd())));
  }
}

// A key/button cap like the game's prompts: rounded box with a short label.
float KeyCap(ImDrawList* dl, ImFont* f, float size, ImVec2 p, const char* text) {
  const ImVec2 ts = f->CalcTextSizeA(size, 1e9f, 0, text);
  const float pad = size * 0.35f;
  const ImVec2 b{p.x + ts.x + pad * 2, p.y + size * 1.35f};
  dl->AddRectFilled(p, b, IM_COL32(20, 18, 18, 230), size * 0.25f);
  dl->AddRect(p, b, kWhite, size * 0.25f, 0, std::max(1.0f, size * 0.07f));
  dl->AddText(f, size, {p.x + pad, p.y + size * 0.17f}, kWhite, text);
  return b.x - p.x;
}

// Names of the confirm/back buttons for the device in use (afro_pad_family).
void ButtonNames(const char** ok, const char** back) {
  const int fam = std::atoi(rex::cvar::GetFlagByName("afro_pad_family").c_str());
  static std::string kb_ok, kb_back;
  switch (fam) {
    case 2: *ok = "X"; *back = "O"; return;      // PlayStation cross / circle
    case 3: *ok = "B"; *back = "A"; return;      // Nintendo, by position
    case 5: {                                    // keyboard: its bindings
      kb_ok = rex::cvar::GetFlagByName("keybind_a");
      kb_back = rex::cvar::GetFlagByName("keybind_b");
      kb_ok = kb_ok.substr(0, kb_ok.find(','));
      kb_back = kb_back.substr(0, kb_back.find(','));
      *ok = kb_ok.empty() ? "Space" : kb_ok.c_str();
      *back = kb_back.empty() ? "E" : kb_back.c_str();
      return;
    }
    default: *ok = "A"; *back = "B"; return;
  }
}

// ------------------------------------------------------------- button icons
// The hints use the same icons as the game's own prompts: glyphs\<family>\*.png
// next to the exe (zzzz-afro-button-glyphs.patch), named by Xbox position.
rex::ui::ImmediateDrawer* g_imm = nullptr;
std::unordered_map<std::string, std::unique_ptr<rex::ui::ImmediateTexture>> g_glyphs;

// --------------------------------------------------------------- achievements
std::function<rex::Runtime*()> g_runtime;
// Achievement icons (title XDBF images), created on the UI thread when the page
// first opens, released in MenuShutdown before the immediate drawer goes.
std::unique_ptr<rex::ui::AchievementIconCache> g_ach_icons;

// The runtime's achievement manager, or nullptr while the game is still
// starting (the kernel state does not exist yet).
rex::system::AchievementManager* Achievements() {
  rex::Runtime* rt = g_runtime ? g_runtime() : nullptr;
  if (!rt || !rt->kernel_state()) return nullptr;
  return &rt->kernel_state()->achievements();
}

struct AchRow {
  rex::system::AchievementInfo info;
  bool unlocked = false;
};
struct AchSummary {
  int unlocked = 0, total = 0, score = 0, score_total = 0;
};
std::vector<AchRow> ReadAchievements(AchSummary* sum) {
  std::vector<AchRow> rows;
  AchSummary s;
  if (auto* m = Achievements()) {
    for (auto& a : m->ListAchievements()) {
      AchRow r{std::move(a), false};
      r.unlocked = m->IsUnlocked(r.info.id);
      ++s.total;
      s.score_total += int(r.info.gamerscore);
      if (r.unlocked) ++s.unlocked, s.score += int(r.info.gamerscore);
      rows.push_back(std::move(r));
    }
  }
  if (sum) *sum = s;
  return rows;
}

rex::ui::ImmediateTexture* AchIcon(const rex::system::AchievementInfo& a) {
  if (!g_ach_icons) {
    rex::Runtime* rt = g_runtime ? g_runtime() : nullptr;
    if (!g_imm || !rt) return nullptr;
    g_ach_icons = std::make_unique<rex::ui::AchievementIconCache>(g_imm, rt);
  }
  return g_ach_icons->GetIcon(a);
}

// Same choice as the GPU plugin's ResolvedFamily: afro_button_glyphs, else the
// device last used. 1 Xbox, 2 PlayStation, 3 Nintendo, 4 Steam, 5 keyboard.
int GlyphFamily() {
  const std::string s = rex::cvar::GetFlagByName("afro_button_glyphs");
  if (s == "xbox") return 1;
  if (s == "playstation" || s == "ps") return 2;
  if (s == "nintendo" || s == "switch") return 3;
  if (s == "steam") return 4;
  if (s == "keyboard") return 5;
  const int pad = std::atoi(rex::cvar::GetFlagByName("afro_pad_family").c_str());
  return (pad >= 1 && pad <= 5) ? pad : 1;
}

#ifdef _WIN32
// PNG to RGBA with WIC; empty on failure.
std::vector<uint8_t> DecodePng(const std::filesystem::path& path, uint32_t& w, uint32_t& h) {
  std::vector<uint8_t> out;
  const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  IWICImagingFactory* factory = nullptr;
  IWICBitmapDecoder* decoder = nullptr;
  IWICBitmapFrameDecode* frame = nullptr;
  IWICFormatConverter* conv = nullptr;
  if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                 IID_PPV_ARGS(&factory))) &&
      SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                   WICDecodeMetadataCacheOnDemand, &decoder)) &&
      SUCCEEDED(decoder->GetFrame(0, &frame)) &&
      SUCCEEDED(factory->CreateFormatConverter(&conv)) &&
      SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                 nullptr, 0.0, WICBitmapPaletteTypeCustom)) &&
      SUCCEEDED(conv->GetSize(&w, &h)) && w > 0 && h > 0 && w <= 1024 && h <= 1024) {
    out.resize(size_t(w) * h * 4);
    if (FAILED(conv->CopyPixels(nullptr, w * 4, UINT(out.size()), out.data()))) out.clear();
  }
  if (conv) conv->Release();
  if (frame) frame->Release();
  if (decoder) decoder->Release();
  if (factory) factory->Release();
  if (SUCCEEDED(co)) CoUninitialize();
  return out;
}

std::filesystem::path GlyphDir() {
  static std::filesystem::path dir = [] {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return std::filesystem::path(std::wstring(buf, n)).parent_path() / "glyphs";
  }();
  return dir;
}
#endif

// UI thread. "playstation/A" -> its texture, or nullptr when there is no icon.
rex::ui::ImmediateTexture* Glyph(const std::string& name) {
  auto it = g_glyphs.find(name);
  if (it != g_glyphs.end()) return it->second.get();
  std::unique_ptr<rex::ui::ImmediateTexture> tex;
#ifdef _WIN32
  if (g_imm) {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> rgba = DecodePng(GlyphDir() / (name + ".png"), w, h);
    if (!rgba.empty()) {
      tex = g_imm->CreateTexture(w, h, rex::ui::ImmediateTextureFilter::kLinear, false,
                                 rgba.data());
    }
  }
#endif
  rex::ui::ImmediateTexture* raw = tex.get();
  g_glyphs.emplace(name, std::move(tex));
  return raw;
}

// The icon for a pad button (Xbox position: A, B, DPAD_LEFT...). On the
// keyboard, the key bound to it (`bind`, e.g. keybind_a) when one is set, like
// the game's keyboard prompts; `key` is the key cap to use for the D-pad.
rex::ui::ImmediateTexture* ButtonGlyph(const char* button, const char* bind, const char* key) {
  static const char* kDirs[] = {"xbox", "xbox", "playstation", "nintendo", "steam", "keyboard"};
  const int fam = GlyphFamily();
  const std::string dir = std::string(kDirs[fam]) + "/";
  if (fam == 5) {
    std::string k = key ? key : "";
    if (bind) {
      k = rex::cvar::GetFlagByName(bind);
      k = k.substr(0, k.find(','));
      const size_t plus = k.rfind('+');
      if (plus != std::string::npos && plus + 1 < k.size()) k = k.substr(plus + 1);
    }
    if (!k.empty()) {
      if (auto* t = Glyph(dir + "key_" + k)) return t;
    }
  }
  return Glyph(dir + button);
}

// Draws the icon `tex` with height `size` at p, or the text key cap when there
// is no icon. Returns the width used.
float Prompt(ImDrawList* dl, ImFont* f, float size, ImVec2 p, rex::ui::ImmediateTexture* tex,
             const char* text) {
  if (!tex) return KeyCap(dl, f, size * 0.62f, {p.x, p.y + size * 0.1f}, text);
  const float w = size * float(tex->width) / float(std::max<uint32_t>(1, tex->height));
  dl->AddImage(reinterpret_cast<ImTextureID>(tex), p, {p.x + w, p.y + size});
  return w;
}

// -------------------------------------------------------------------- dialog
class MenuDialog : public rex::ui::ImGuiDialog {
 public:
  explicit MenuDialog(rex::ui::ImGuiDrawer* d) : ImGuiDialog(d), items_(MakeItems()) {
    Load();
    sel_ = Next(-1, 1);
    opened_ = clk::now();
  }

 protected:
  void OnDraw(ImGuiIO& io) override;

 private:
  void Load();
  // Achievements tab: a snapshot of the list, taken when it opens.
  void OpenAchievements() {
    ach_ = ReadAchievements(&ach_sum_);
    ach_sel_ = 0;
    ach_scroll_ = 0;
    page_ = true;
  }
  void DrawAchievements(ImDrawList* dl, float x0, float x1, float top, float bottom, float s,
                        const std::function<ImU32(ImU32, float)>& A);
  void DrawTabs(ImDrawList* dl, float x, float y, float x_max, float s,
                const std::function<ImU32(ImU32, float)>& A);
  bool IsSetting(int i) const {
    return items_[i].kind == Item::kChoice || items_[i].kind == Item::kSlider;
  }
  int Next(int from, int dir) const {
    int i = from;
    for (int n = 0; n < int(items_.size()); ++n) {
      i = (i + dir + int(items_.size())) % int(items_.size());
      if (items_[i].kind != Item::kHeader) return i;
    }
    return 0;
  }
  void Change(int dir);
  bool Pressed(uint32_t now, uint32_t mask, bool repeat);

  std::vector<Item> items_;
  std::vector<int> value_;  // choice index or slider value per item
  int sel_ = 0;
  float scroll_ = 0;
  uint32_t prev_buttons_ = 0xFFFF;  // ignore what is held when the menu opens
  clk::time_point repeat_at_[16]{};
  clk::time_point opened_;
  bool page_ = false;  // false: Options tab, true: Achievements tab
  std::vector<AchRow> ach_;
  AchSummary ach_sum_;
  int ach_sel_ = 0;
  float ach_scroll_ = 0;
};

// The achievement list between top and bottom, from x0 to x1: summary line with
// a progress bar, then one row per achievement (icon, name, gamerscore,
// description). Locked ones are dimmed; the selected row scrolls into view.
void MenuDialog::DrawAchievements(ImDrawList* dl, float x0, float x1, float top, float bottom,
                                  float s, const std::function<ImU32(ImU32, float)>& A) {
  ImFont* fI = g_font_item ? g_font_item : ImGui::GetFont();
  ImFont* fS = g_font_small ? g_font_small : ImGui::GetFont();
  if (ach_.empty()) {
    dl->AddText(fS, 28 * s, {x0, top + 10 * s}, A(kGrey, 1), Tr(kAchNone));
    return;
  }
  // Summary: "10 / 48 unlocked" and "65G / 1000G", progress bar below.
  char left[96], right[48];
  std::snprintf(left, sizeof(left), "%d / %d  %s", ach_sum_.unlocked, ach_sum_.total, Tr(kAchUnlocked));
  std::snprintf(right, sizeof(right), "%dG / %dG", ach_sum_.score, ach_sum_.score_total);
  dl->AddText(fS, 28 * s, {x0, top}, A(kWhite, 1), left);
  const float rw = fS->CalcTextSizeA(28 * s, 1e9f, 0, right).x;
  dl->AddText(fS, 28 * s, {x1 - rw, top}, A(kWhite, 1), right);
  const float by = top + 46 * s;
  const float f = ach_sum_.total ? float(ach_sum_.unlocked) / float(ach_sum_.total) : 0.0f;
  dl->AddRectFilled({x0, by - 3 * s}, {x1, by + 3 * s}, A(IM_COL32(70, 66, 62, 255), 1));
  dl->AddRectFilled({x0, by - 3 * s}, {x0 + (x1 - x0) * f, by + 3 * s}, A(kRed, 1));

  // List.
  const float ltop = by + 26 * s;
  const float rowH = 104 * s, icon = 72 * s;
  const float view = bottom - ltop;
  const float y_sel = ach_sel_ * rowH;
  if (y_sel + rowH * 2 - view > ach_scroll_) ach_scroll_ = y_sel + rowH * 2 - view;
  if (y_sel - rowH < ach_scroll_) ach_scroll_ = std::max(0.0f, y_sel - rowH);
  ach_scroll_ = std::clamp(ach_scroll_, 0.0f, std::max(0.0f, rowH * ach_.size() - view));
  const float sx = x1 + 14 * s;  // scroll bar, right of the list
  dl->PushClipRect({x0 - 40 * s, ltop - 4 * s}, {x1 + 24 * s, bottom + 4 * s}, true);
  const float tx = x0 + icon + 22 * s;
  for (size_t i = 0; i < ach_.size(); ++i) {
    const float yy = ltop + i * rowH - ach_scroll_;
    if (yy < ltop - rowH || yy > bottom) continue;
    const AchRow& r = ach_[i];
    const bool on = int(i) == ach_sel_;
    if (on)
      Brush(dl, {x0 - 30 * s, yy + rowH * 0.5f}, {x1 + 10 * s, yy + rowH * 0.47f}, rowH * 0.98f,
            A(IM_COL32(120, 8, 12, 150), 1), 97 + unsigned(i));
    if (r.unlocked) dl->AddRectFilled({x0 - 14 * s, yy + 14 * s}, {x0 - 8 * s, yy + rowH - 14 * s}, A(kRed, 1));
    if (rex::ui::ImmediateTexture* t = AchIcon(r.info)) {
      const ImU32 tint = r.unlocked ? IM_COL32(255, 255, 255, 255) : IM_COL32(150, 150, 150, 110);
      dl->AddImage(reinterpret_cast<ImTextureID>(t), {x0, yy + (rowH - icon) * 0.5f},
                   {x0 + icon, yy + (rowH + icon) * 0.5f}, {0, 0}, {1, 1}, A(tint, 1));
    } else {
      dl->AddRect({x0, yy + (rowH - icon) * 0.5f}, {x0 + icon, yy + (rowH + icon) * 0.5f},
                  A(kDim, 1), 4 * s, 0, 2 * s);
    }
    char gs[16];
    std::snprintf(gs, sizeof(gs), "%uG", r.info.gamerscore);
    const float gw = fI->CalcTextSizeA(30 * s, 1e9f, 0, gs).x;
    dl->AddText(fI, 30 * s, {x1 - gw, yy + 12 * s}, A(r.unlocked ? kWhite : kDim, 1), gs);
    const ImU32 nc = r.unlocked || on ? kWhite : kGrey;
    dl->AddText(fI, 30 * s, {tx, yy + 12 * s}, A(nc, 1), r.info.label.c_str(), nullptr);
    const std::string& desc = r.unlocked ? r.info.description : r.info.unachieved_description;
    dl->AddText(fS, 22 * s, {tx, yy + 52 * s}, A(r.unlocked ? kGrey : kDim, 1), desc.c_str(), nullptr,
                x1 - tx - 10 * s);
  }
  dl->PopClipRect();
  // Scroll bar.
  const float content = rowH * ach_.size();
  if (content > view) {
    const float th = std::max(30 * s, view * view / content);
    const float ty = ltop + (view - th) * (ach_scroll_ / (content - view));
    dl->AddRectFilled({sx, ltop}, {sx + 4 * s, bottom}, A(IM_COL32(70, 66, 62, 255), 1));
    dl->AddRectFilled({sx, ty}, {sx + 4 * s, ty + th}, A(kRed, 1));
  }
}

void MenuDialog::Load() {
  const auto cfg = ReadCfg();
  value_.assign(items_.size(), 0);
  for (size_t i = 0; i < items_.size(); ++i) {
    const Item& it = items_[i];
    if (it.kind == Item::kSlider) {
      const std::string s = CfgGet(cfg, it.key);
      value_[i] = std::clamp(s.empty() ? it.def : std::atoi(s.c_str()), it.lo, it.hi);
    } else if (it.kind == Item::kChoice) {
      auto get = [&](const std::string& k) {
        std::string s = CfgGet(cfg, k);
        if (s.empty())
          for (const auto& [dk, dv] : it.defaults)
            if (dk == k) s = dv;
        return s;
      };
      for (size_t c = 0; c < it.choices.size(); ++c) {
        bool match = true;
        for (const auto& [k, v] : it.choices[c].cfg)
          if (!(get(k) == v || (v == "0" && get(k).empty()))) match = false;
        if (match) {
          value_[i] = int(c);
          break;
        }
      }
    }
  }
}

void MenuDialog::Change(int dir) {
  Item& it = items_[sel_];
  if (it.kind == Item::kChoice) {
    const int n = int(it.choices.size());
    value_[sel_] = (value_[sel_] + dir + n) % n;
    CfgSet(it.choices[value_[sel_]].cfg);
    if (it.apply) it.apply(value_[sel_]);
    Load();  // Changing the frame rate can also change the VSync mode.
  } else if (it.kind == Item::kSlider) {
    value_[sel_] = std::clamp(value_[sel_] + dir * it.step, it.lo, it.hi);
    CfgSet({{it.key, std::to_string(value_[sel_])}});
    if (it.apply) it.apply(value_[sel_]);
  }
}

// The two tabs in the title font, with the LB and RB icons either side. The open
// one is white with the brush underline, the other grey. Shrinks to fit x_max.
void MenuDialog::DrawTabs(ImDrawList* dl, float x, float y, float x_max, float s,
                          const std::function<ImU32(ImU32, float)>& A) {
  ImFont* fT = g_font_title ? g_font_title : ImGui::GetFont();
  ImFont* fS = g_font_small ? g_font_small : ImGui::GetFont();
  rex::ui::ImmediateTexture* lb = ButtonGlyph("LB", "keybind_left_shoulder", nullptr);
  rex::ui::ImmediateTexture* rb = ButtonGlyph("RB", "keybind_right_shoulder", nullptr);
  const char* names[2] = {Tr(kTitle), Tr(kAchTitle)};
  float size = 72 * s, gs = 46 * s, gap = 44 * s;
  const auto glyph_w = [&](rex::ui::ImmediateTexture* t, const char* text) {
    if (t) return gs * float(t->width) / float(std::max<uint32_t>(1, t->height));
    return fS->CalcTextSizeA(gs * 0.62f, 1e9f, 0, text).x + gs * 0.62f;
  };
  const float total = glyph_w(lb, "LB") + glyph_w(rb, "RB") + 3 * gap +
                      fT->CalcTextSizeA(size, 1e9f, 0, names[0]).x +
                      fT->CalcTextSizeA(size, 1e9f, 0, names[1]).x;
  if (total > x_max - x) {
    const float k = (x_max - x) / total;
    size *= k;
    gs *= k;
    gap *= k;
  }
  const float gy = y + size * 0.55f - gs * 0.5f;
  x += Prompt(dl, fS, gs, {x, gy}, lb, "LB") + gap;
  for (int i = 0; i < 2; ++i) {
    const bool open = (i == 1) == page_;
    const float w = fT->CalcTextSizeA(size, 1e9f, 0, names[i]).x;
    if (open) {
      dl->AddText(fT, size, {x + 4 * s, y + 4 * s}, A(IM_COL32(0, 0, 0, 200), 1), names[i]);
      Brush(dl, {x - 10 * s, y + size * 1.2f}, {x + w + 20 * s, y + size * 1.1f}, 16 * s,
            A(kRed, 1), 3);
    }
    dl->AddText(fT, size, {x, y}, A(open ? kWhite : kDim, 1), names[i]);
    x += w + gap;
  }
  Prompt(dl, fS, gs, {x, gy}, rb, "RB");
}

bool MenuDialog::Pressed(uint32_t now, uint32_t mask, bool repeat) {
  int bit = 0;
  while (bit < 16 && !(mask & (1u << bit))) ++bit;
  const auto t = clk::now();
  if ((now & mask) && !(prev_buttons_ & mask)) {
    repeat_at_[bit] = t + std::chrono::milliseconds(380);
    return true;
  }
  if (repeat && (now & mask) && (prev_buttons_ & mask) && t >= repeat_at_[bit]) {
    repeat_at_[bit] = t + std::chrono::milliseconds(70);
    return true;
  }
  return false;
}

void MenuDialog::OnDraw(ImGuiIO& io) {
  // ---- input: the game's pad state (keyboard included through its bindings)
  uint32_t b = PadButtons();
  // Arrows, Enter and Esc work too, whatever the bindings or control mode. They
  // are merged before edge detection, so a key that is also a pad button counts once.
  if (ImGui::IsKeyDown(ImGuiKey_UpArrow)) b |= kUp;
  if (ImGui::IsKeyDown(ImGuiKey_DownArrow)) b |= kDown;
  if (ImGui::IsKeyDown(ImGuiKey_LeftArrow)) b |= kLeft;
  if (ImGui::IsKeyDown(ImGuiKey_RightArrow)) b |= kRight;
  if (ImGui::IsKeyDown(ImGuiKey_Enter)) b |= kA;
  if (ImGui::IsKeyDown(ImGuiKey_Escape)) b |= kB;
  if (prev_buttons_ == 0xFFFF) prev_buttons_ = b;  // first frame
  // Enter is A here and, in the default key bindings, also the game's Start;
  // Esc is B here and also the game's Back. When both come together it is A
  // (select) or B (back), not Start or Back (close the menu).
  const bool a = Pressed(b, kA, false);
  const bool start = Pressed(b, kStart, false) && !(b & kA);
  const bool back_btn = Pressed(b, kBack, false) && !(b & kB);
  bool close = false;
  // LB / RB (L1 / R1; keys 1 / 3 in the default bindings) switch between the
  // two tabs, Options and Achievements.
  if (Pressed(b, kLB, false) || Pressed(b, kRB, false)) {
    if (page_) page_ = false;
    else OpenAchievements();
  } else if (page_) {
    // Achievements tab: up/down one row, left/right five; back returns to the
    // Options tab, Start/Back close the menu. Nothing here changes a setting.
    const int n = int(ach_.size());
    if (n > 0) {
      if (Pressed(b, kUp, true)) ach_sel_ = std::max(0, ach_sel_ - 1);
      if (Pressed(b, kDown, true)) ach_sel_ = std::min(n - 1, ach_sel_ + 1);
      if (Pressed(b, kLeft, true)) ach_sel_ = std::max(0, ach_sel_ - 5);
      if (Pressed(b, kRight, true)) ach_sel_ = std::min(n - 1, ach_sel_ + 5);
    }
    if (Pressed(b, kB, false)) page_ = false;
    close = start || back_btn;
  } else {
    if (Pressed(b, kUp, true)) sel_ = Next(sel_, -1);
    if (Pressed(b, kDown, true)) sel_ = Next(sel_, 1);
    if (Pressed(b, kLeft, true)) Change(-1);
    if (Pressed(b, kRight, true)) Change(1);
    close = Pressed(b, kB, false) || start || back_btn;
    if (a) {
      if (items_[sel_].kind == Item::kResume) close = true;
      else Change(1);
    }
  }
  prev_buttons_ = b;
  if (close) {
    MenuToggle();  // destroys this dialog after the frame
    return;
  }

  // ---- drawing
  const float W = io.DisplaySize.x, H = io.DisplaySize.y;
  const float s = H / 1080.0f;
  ImFont* fI = g_font_item ? g_font_item : ImGui::GetFont();
  ImFont* fS = g_font_small ? g_font_small : ImGui::GetFont();
  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize(io.DisplaySize);
  ImGui::Begin("##afro_menu", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const float fade = std::min(1.0f, std::chrono::duration<float>(clk::now() - opened_).count() / 0.18f);
  const auto A = [fade](ImU32 c, float a = 1.0f) {
    return (c & 0x00FFFFFF) | (ImU32(((c >> 24) & 0xFF) * a * fade) << 24);
  };

  // Dim the paused game only lightly on the left: L3 + R3 also shows the game's
  // own stats there (top left), which stay readable. The red ink of the game's
  // menus sweeps up from the bottom-left corner, below them.
  dl->AddRectFilled({0, 0}, {W, H}, A(IM_COL32(8, 6, 6, 110)));
  Brush(dl, {-90 * s, H * 1.06f}, {W * 0.33f, H * 0.66f}, 230 * s, A(kRedDark, 0.75f), 7);
  Brush(dl, {-20 * s, H * 1.10f}, {W * 0.27f, H * 0.74f}, 110 * s, A(kRed, 0.55f), 11);
  Brush(dl, {W * 0.70f, H * 1.04f}, {W * 1.06f, H * 0.55f}, 150 * s, A(kRedDark, 0.45f), 23);
  // Black panel behind the list, with a soft left edge.
  const float px0 = W * 0.35f, px1 = std::min(W - 40 * s, px0 + 1100 * s);
  dl->AddRectFilledMultiColor({px0 - 60 * s, 0}, {px0, H}, A(IM_COL32(0, 0, 0, 0)),
                              A(IM_COL32(0, 0, 0, 215)), A(IM_COL32(0, 0, 0, 215)),
                              A(IM_COL32(0, 0, 0, 0)));
  dl->AddRectFilled({px0, 0}, {W, H}, A(IM_COL32(0, 0, 0, 215)));

  // Tabs as the title: [LB] OPTIONS  ACHIEVEMENTS [RB], a brush under the open one.
  const float tx = px0 + 40 * s, ty = H * 0.07f;
  DrawTabs(dl, tx, ty, px1 - 40 * s, s, A);

  const char *ok, *back;
  ButtonNames(&ok, &back);
  const float hs = 24 * s;
  const float gs = 38 * s;  // icon height, centred on the hint text
  const float hy = H - 78 * s;
  const ImVec2 gp{0, hy + 2 * s + hs * 0.5f - gs * 0.5f};

  const float top = ty + 140 * s, bottom = H - 120 * s;
  const float lx = tx, vx = std::min(px1 - 40 * s, lx + 980 * s);
  if (page_) {
    DrawAchievements(dl, lx, vx, top, bottom, s, A);
    // Hints: [back] Back, and where the unlocks are kept.
    float hx = px0 + 40 * s;
    hx += Prompt(dl, fS, gs, {hx, gp.y}, ButtonGlyph("B", "keybind_b", nullptr), back) + 10 * s;
    dl->AddText(fS, hs, {hx, hy + 2 * s}, A(kGrey), Tr(kHintReturn));
    dl->AddText(fS, 20 * s, {px0 + 40 * s, H - 40 * s}, A(kDim), Tr(kAchLocal));
    ImGui::End();
    return;
  }

  // List (scrolls to keep the selection in view).
  const float rowH = 44 * s, headH = 58 * s;
  std::vector<float> ys(items_.size());
  float y = 0;
  for (size_t i = 0; i < items_.size(); ++i) {
    if (items_[i].kind == Item::kHeader) y += (i ? 14 * s : 0);
    if (items_[i].kind == Item::kResume) y += 18 * s;
    ys[i] = y;
    y += items_[i].kind == Item::kHeader ? headH : rowH;
  }
  const float view = bottom - top;
  const float want_lo = ys[sel_] - rowH * 2, want_hi = ys[sel_] + rowH * 3 - view;
  if (want_hi > scroll_) scroll_ = want_hi;
  if (want_lo < scroll_) scroll_ = std::max(0.0f, want_lo);
  dl->PushClipRect({px0, top - 6 * s}, {W, bottom + 6 * s}, true);
  for (size_t i = 0; i < items_.size(); ++i) {
    const Item& it = items_[i];
    const float yy = top + ys[i] - scroll_;
    if (yy < top - headH || yy > bottom) continue;
    if (it.kind == Item::kHeader) {
      dl->AddText(fS, 28 * s, {lx, yy + 16 * s}, A(kRed), Tr(it.label));
      const float hw = fS->CalcTextSizeA(28 * s, 1e9f, 0, Tr(it.label)).x;
      dl->AddLine({lx + hw + 16 * s, yy + 32 * s}, {vx, yy + 32 * s}, A(kRedDark), 2 * s);
      continue;
    }
    const bool on = int(i) == sel_;
    if (on) Brush(dl, {lx - 30 * s, yy + rowH * 0.52f}, {vx + 20 * s, yy + rowH * 0.48f}, rowH * 1.02f,
                  A(IM_COL32(120, 8, 12, 150)), 41 + unsigned(i));
    const ImU32 lc = on ? kWhite : kGrey;
    dl->AddText(fI, 34 * s, {lx, yy + 3 * s}, A(lc), Tr(it.label));
    if (it.kind == Item::kResume) continue;
    std::string val;
    if (it.kind == Item::kChoice) {
      val = it.choices[value_[i]].label[Lang()];
    } else {
      char buf[32];
      if (it.scale == 100) std::snprintf(buf, sizeof(buf), "%d.%02d", value_[i] / 100, value_[i] % 100);
      else std::snprintf(buf, sizeof(buf), "%d%s", value_[i], it.unit);
      val = buf;
    }
    const float vw = fI->CalcTextSizeA(32 * s, 1e9f, 0, val.c_str()).x;
    float vxr = vx;
    if (it.restart) {
      const std::string note = std::string("(") + Tr(kRestart) + ")";
      const float nw = fS->CalcTextSizeA(22 * s, 1e9f, 0, note.c_str()).x;
      dl->AddText(fS, 22 * s, {vx - nw, yy + 11 * s}, A(kDim), note.c_str());
      vxr = vx - nw - 18 * s;
    }
    const float vstart = vxr - vw - (on ? 30 * s : 0);
    if (it.kind == Item::kSlider) {
      // Bar under the number.
      const float bw = 260 * s, bx0 = vstart - bw - 26 * s, by = yy + rowH * 0.5f;
      const float f = float(value_[i] - it.lo) / float(it.hi - it.lo);
      dl->AddRectFilled({bx0, by - 3 * s}, {bx0 + bw, by + 3 * s}, A(IM_COL32(70, 66, 62, 255)));
      dl->AddRectFilled({bx0, by - 3 * s}, {bx0 + bw * f, by + 3 * s}, A(on ? kRed : kRedDark));
      dl->AddCircleFilled({bx0 + bw * f, by}, 8 * s, A(on ? kWhite : kGrey));
    }
    if (on) {
      // Arrows either side of the value, like the game's selectors.
      const float cy = yy + rowH * 0.52f, ah = 9 * s;
      const float lxa = vxr - vw - 34 * s, rxa = vxr + 4 * s;
      dl->AddTriangleFilled({lxa, cy}, {lxa + ah * 1.3f, cy - ah}, {lxa + ah * 1.3f, cy + ah}, A(kRed));
      dl->AddTriangleFilled({rxa + ah * 1.3f, cy}, {rxa, cy - ah}, {rxa, cy + ah}, A(kRed));
      dl->AddText(fI, 32 * s, {vxr - vw - 12 * s, yy + 4 * s}, A(kWhite), val.c_str());
    } else {
      dl->AddText(fI, 32 * s, {vxr - vw, yy + 4 * s}, A(kGrey), val.c_str());
    }
  }
  dl->PopClipRect();

  // Hints, bottom right like the game's. On a setting A steps to the next value
  // like right does, so both show as "Change": [<][>][ok] Change  [back] Back.
  // On "Back to the game": [ok] Select  [back] Back.
  float hx = px0 + 40 * s;
  rex::ui::ImmediateTexture* ok_tex = ButtonGlyph("A", "keybind_a", nullptr);
  if (IsSetting(sel_)) {
    rex::ui::ImmediateTexture* left = ButtonGlyph("DPAD_LEFT", nullptr, "Left");
    rex::ui::ImmediateTexture* right = ButtonGlyph("DPAD_RIGHT", nullptr, "Right");
    if (left && right) {
      hx += Prompt(dl, fS, gs, {hx, gp.y}, left, "") + 2 * s;
      hx += Prompt(dl, fS, gs, {hx, gp.y}, right, "") + 2 * s;
    } else {
      dl->AddText(fS, hs, {hx, hy + 2 * s}, A(kWhite), "\xE2\x97\x84 \xE2\x96\xBA");  // ◄ ►
      hx += fS->CalcTextSizeA(hs, 1e9f, 0, "\xE2\x97\x84 \xE2\x96\xBA").x + 8 * s;
    }
    hx += Prompt(dl, fS, gs, {hx, gp.y}, ok_tex, ok) + 10 * s;
    dl->AddText(fS, hs, {hx, hy + 2 * s}, A(kGrey), Tr(kHintChange));
    hx += fS->CalcTextSizeA(hs, 1e9f, 0, Tr(kHintChange)).x + 34 * s;
  } else {
    hx += Prompt(dl, fS, gs, {hx, gp.y}, ok_tex, ok) + 10 * s;
    dl->AddText(fS, hs, {hx, hy + 2 * s}, A(kGrey), Tr(kHintSelect));
    hx += fS->CalcTextSizeA(hs, 1e9f, 0, Tr(kHintSelect)).x + 34 * s;
  }
  hx += Prompt(dl, fS, gs, {hx, gp.y}, ButtonGlyph("B", "keybind_b", nullptr), back) + 10 * s;
  dl->AddText(fS, hs, {hx, hy + 2 * s}, A(kGrey), Tr(kHintBack));
  dl->AddText(fS, 20 * s, {px0 + 40 * s, H - 40 * s}, A(kDim), Tr(kHintKeys));
  ImGui::End();
}

// ---------------------------------------------------------------------- state
rex::ui::ImGuiDrawer* g_drawer = nullptr;
std::function<void(std::function<void()>)> g_post_ui;
std::unique_ptr<MenuDialog> g_dialog;
std::atomic<bool> g_open{false};
std::atomic<bool> g_closing{false};

// Start-up hint (afro_options_hint): a few seconds after the game starts, a small
// note at the bottom left says how to open these options, with the device's
// icons. Fades out by itself, or as soon as the menu opens.
class HintDialog : public rex::ui::ImGuiDialog {
 public:
  explicit HintDialog(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer), shown_(clk::now()) {}

 protected:
  void OnDraw(ImGuiIO& io) override;

 private:
  clk::time_point shown_;
  bool ending_ = false;
};
std::unique_ptr<HintDialog> g_hint;

void HintDialog::OnDraw(ImGuiIO& io) {
  constexpr float kIn = 0.4f, kHold = 10.0f, kOut = 0.8f;
  const float t = std::chrono::duration<float>(clk::now() - shown_).count();
  if (t > kIn + kHold + kOut || g_open) {
    if (!ending_) {
      ending_ = true;
      if (g_post_ui) g_post_ui([] { g_hint.reset(); });
    }
    return;
  }
  const float a = t < kIn ? t / kIn : t > kIn + kHold ? 1.0f - (t - kIn - kHold) / kOut : 1.0f;
  const auto A = [a](ImU32 c, float k = 1.0f) {
    return (c & 0x00FFFFFF) | (ImU32(((c >> 24) & 0xFF) * k * a) << 24);
  };
  const float H = io.DisplaySize.y, s = H / 1080.0f;
  ImFont* fS = g_font_small ? g_font_small : ImGui::GetFont();
  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize(io.DisplaySize);
  ImGui::Begin("##afro_hint", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const float ts = 28 * s, gs = 44 * s, gap = 10 * s;
  // F1 only when the controls are set to Keyboard. Otherwise both: in Auto the
  // icons follow the keyboard until a controller is used, and a controller
  // player may not have touched it yet (Xbox icons until then).
  const bool keyboard = rex::cvar::GetFlagByName("afro_button_glyphs") == "keyboard";
  static const char* kDirs[] = {"xbox", "xbox", "playstation", "nintendo", "steam", "xbox"};
  const std::string pad_dir = std::string(kDirs[GlyphFamily()]) + "/";
  rex::ui::ImmediateTexture* g1 = keyboard ? Glyph("keyboard/key_F1") : Glyph(pad_dir + "LS");
  rex::ui::ImmediateTexture* g2 = keyboard ? nullptr : Glyph(pad_dir + "RS");
  // One row of parts: text, or an icon (key cap text when the icon is missing).
  struct Part { const char* text; rex::ui::ImmediateTexture* tex; bool icon; };
  std::vector<Part> parts;
  if (keyboard) {
    parts = {{"F1", g1, true}, {Tr(kStartOptions), nullptr, false}};
  } else {
    parts = {{Tr(kStartHold), nullptr, false}, {"L3", g1, true}, {"+", nullptr, false},
             {"R3", g2, true}, {Tr(kStartOr), nullptr, false},
             {"F1", Glyph("keyboard/key_F1"), true}, {Tr(kStartOptions), nullptr, false}};
  }
  auto width = [&](const Part& p) {
    if (!p.icon) return fS->CalcTextSizeA(ts, 1e9f, 0, p.text).x;
    if (!p.tex) return fS->CalcTextSizeA(ts * 0.62f, 1e9f, 0, p.text).x + ts * 0.62f * 0.7f;
    return gs * float(p.tex->width) / float(std::max<uint32_t>(1, p.tex->height));
  };
  float w = 0;
  for (const Part& p : parts) w += width(p) + gap;
  const float pad = 22 * s, x0 = 48 * s, y1 = H - 64 * s, y0 = y1 - gs - pad;
  dl->AddRectFilled({x0, y0}, {x0 + w - gap + pad * 2, y1}, A(IM_COL32(0, 0, 0, 190)), 10 * s);
  dl->AddRectFilled({x0, y0}, {x0 + 6 * s, y1}, A(kRed));
  float x = x0 + pad;
  const float cy = (y0 + y1) * 0.5f;
  for (size_t i = 0; i < parts.size(); ++i) {
    const Part& p = parts[i];
    if (!p.icon) {
      const bool last = i + 1 == parts.size();
      dl->AddText(fS, ts, {x, cy - ts * 0.6f}, A(last ? kWhite : kGrey), p.text);
    } else if (p.tex) {
      dl->AddImage(reinterpret_cast<ImTextureID>(p.tex), {x, cy - gs * 0.5f},
                   {x + width(p), cy + gs * 0.5f}, {0, 0}, {1, 1}, A(IM_COL32(255, 255, 255, 255)));
    } else {
      KeyCap(dl, fS, ts * 0.62f, {x, cy - ts * 0.45f}, p.text);
    }
    x += width(p) + gap;
  }
  ImGui::End();
}

}  // namespace

void MenuAddFonts(ImFontAtlas* atlas) {
#ifdef _WIN32
  // Latin-1 and Latin Extended-A (the game's achievement texts: œ...), dashes,
  // quotes, the trademark sign and the ◄ ► hint arrows.
  static const ImWchar ranges[] = {0x0020, 0x017F, 0x2010, 0x203A, 0x2122, 0x2122,
                                   0x25A0, 0x25FF, 0};
  const char* bold = "C:\\Windows\\Fonts\\segoeuib.ttf";
  const char* semi = "C:\\Windows\\Fonts\\seguisb.ttf";
  std::error_code ec;
  if (std::filesystem::exists(bold, ec)) {
    ImFontConfig c;
    c.OversampleH = 2;
    g_font_title = atlas->AddFontFromFileTTF(bold, 84.0f, &c, ranges);
    g_font_item = atlas->AddFontFromFileTTF(bold, 34.0f, &c, ranges);
  }
  if (std::filesystem::exists(semi, ec)) {
    ImFontConfig c;
    c.OversampleH = 2;
    g_font_small = atlas->AddFontFromFileTTF(semi, 28.0f, &c, ranges);
  } else {
    g_font_small = g_font_item;
  }
#else
  (void)atlas;
#endif
}

void MenuInit(rex::ui::ImGuiDrawer* drawer, rex::ui::ImmediateDrawer* immediate,
              std::function<void(std::function<void()>)> post_ui,
              std::function<rex::Runtime*()> runtime) {
  g_drawer = drawer;
  g_imm = immediate;
  g_post_ui = std::move(post_ui);
  g_runtime = std::move(runtime);
}

void MenuToggle() {
  if (!g_drawer) return;
  if (g_dialog) {
    if (g_closing) return;
    // Closing from the dialog's own draw: destroy it after this frame.
    g_closing = true;
    if (g_post_ui) {
      g_post_ui([] {
        g_dialog.reset();
        g_closing = false;
        g_open = false;
        BlockGuestInput(false);
        REXLOG_INFO("afro menu: closed");
      });
    }
    return;
  }
  if (g_closing) return;
  BlockGuestInput(true);
  g_dialog = std::make_unique<MenuDialog>(g_drawer);
  g_open = true;
  REXLOG_INFO("afro menu: opened");
}

void MenuGuestFrame() {
  // Start-up hint, once, 4 s after the first frame.
  static clk::time_point first_frame{};
  static bool hint_sent = false;
  if (!hint_sent) {
    if (first_frame.time_since_epoch().count() == 0) {
      first_frame = clk::now();
    } else if (clk::now() - first_frame > std::chrono::seconds(4)) {
      hint_sent = true;
      if (REXCVAR_GET(afro_options_hint) && g_post_ui)
        g_post_ui([] {
          if (g_drawer && !g_open && !g_hint) g_hint = std::make_unique<HintDialog>(g_drawer);
        });
    }
  }
  // Hold both stick clicks for half a second to open it.
  static clk::time_point held_since{};
  static bool latched = false;
  if (!g_open) {
    const uint32_t b = PadButtons();
    if ((b & (kL3 | kR3)) == (kL3 | kR3)) {
      if (held_since.time_since_epoch().count() == 0) held_since = clk::now();
      if (!latched && clk::now() - held_since > std::chrono::milliseconds(500)) {
        latched = true;
        if (g_post_ui) g_post_ui([] { if (!g_open) MenuToggle(); });
      }
    } else {
      held_since = {};
      latched = false;
    }
  }
  // Pause: the game's frame waits here while the menu is open.
  while (g_open) std::this_thread::sleep_for(std::chrono::milliseconds(10));
}

void MenuShutdown() {
  g_open = false;
  // Before the app destroys the immediate drawer the icons belong to.
  g_dialog.reset();
  g_hint.reset();
  g_glyphs.clear();
  g_ach_icons.reset();
  g_imm = nullptr;
  g_runtime = nullptr;
}

void CfgStore(const char* key, const std::string& value) { CfgSet({{key, value}}); }

}  // namespace afro
