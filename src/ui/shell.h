#pragma once

#include "apps/app.h"
#include "core/clock.h"
#include "core/games_data.h"
#include "core/home_layout.h"
#include "core/library.h"
#include "core/package.h"
#include "core/persistence.h"
#include "core/renderer.h"
#include "core/theme.h"
#include "core/timers.h"
#include "ui/first_run.h"
#include "ui/folder_app.h"
#include "ui/launcher.h"
#include "ui/screensaver.h"
#include "ui/time_editor.h"

namespace lw {

// Chef d'orchestre : lanceur, app ouverte, transitions zoom entre les deux,
// thème global, heure. HOME quitte LiteWorks depuis n'importe où.
class Shell : public Drawable {
 public:
  // Les `extensions` premières apps peuvent être désactivées (Paramètres >
  // Extensions) : elles restent installées mais n'apparaissent plus sur
  // l'accueil. Les kBuiltinExtensions premières sont intégrées (la 1re est
  // l'Horloge, désactivée par défaut) ; les suivantes sont les emplacements
  // des plugins script (données externes, section PLUG).
  // Les données externes (section CONF) peuvent aussi ne pas installer une
  // extension intégrée : elle disparaît alors aussi de Paramètres.
  static constexpr int kMaxApps = 40;
  static constexpr int kBuiltinExtensions = 30;
  static constexpr int kMaxExtensions = kBuiltinExtensions + Package::kMaxPlugins;
  // Tout sauf l'Horloge (bit 0) et le Compte à rebours (bit 4).
  static constexpr uint64_t kDefaultExtensions = ~((1ull << 0) | (1ull << 4));  // (masques sur 64 bits : 27 + 8 extensions)

  Shell(App* const* apps, int count, int extensions);

  void update(const Input& in, uint32_t dtMs);
  void draw(Canvas& c) override;

  bool needsRedraw() const { return m_dirty; }
  void clearDirty() { m_dirty = false; }
  void invalidate() { m_dirty = true; }

  void openApp(int index);
  void closeApp();
  void quit() { m_quit = true; }
  bool quitRequested() const { return m_quit; }

  // Veille (touche marche/arrêt) : écran et rétroéclairage coupés, l'app
  // ne fait plus que guetter la touche.
  bool asleep() const { return m_backlightOff; }
  // Après une extinction réelle, l'écran est à renvoyer en entier.
  bool takeFullRedraw() {
    bool r = m_fullRedraw;
    m_fullRedraw = false;
    return r;
  }
  int& powerMode() { return m_powerMode; }  // 0 extinction réelle, 1 écran éteint
  void setFrameTime(uint32_t ms) { m_frameMs = ms; }

  ThemeManager& themes() { return m_themes; }
  const Palette& palette() const { return m_themes.palette(); }
  const Library& library() const { return m_library; }
  Clock& clock() { return m_clock; }
  const Clock& clock() const { return m_clock; }
  ClockSettings& clockSettings() { return m_clockSettings; }
  const ClockSettings& clockSettings() const { return m_clockSettings; }
  SnakePrefs& snakePrefs() { return m_snakePrefs; }
  // Jeux : réglages, records, parties en cours (fichier lwgames.sav).
  GameData& games() { return m_games; }
  UiSettings& uiSettings() { return m_ui; }
  ScreenSaverSettings& saverSettings() { return m_saverSettings; }
  void startScreensaver();  // aussi l'aperçu depuis Paramètres
  // Facteur de durée des animations : rapides 0,7 · normales 1 · douces 1,4.
  float animScale() const {
    static const float kScales[3] = {0.7f, 1.0f, 1.4f};
    return kScales[clamp(m_ui.animSpeed, 0, 2)];
  }
  Persistence& persistence() { return m_persistence; }
  // Premier lancement terminé (animation + assistant) : sauvegardé.
  int& setupDone() { return m_setupDone; }

  // Extensions activables.
  int extensionCount() const { return m_extensionCount; }
  const App* extension(int i) const { return m_apps[i]; }
  bool extensionEnabled(int i) const { return extensionInstalled(i) && ((m_extensions >> i) & 1ull); }
  bool extensionInstalled(int i) const { return i >= 0 && i < m_extensionCount && ((m_extInstalled >> i) & 1ull); }
  const Package& package() const { return m_package; }
  void setExtensionEnabled(int i, bool on);
  uint64_t& extensionMask() { return m_extensions; }  // pour la sauvegarde
  void applyExtensions();  // reconstruit la liste de l'accueil (et des dossiers)

  // Organisation de l'accueil (ordre, dossiers) : voir core/home_layout.h.
  HomeLayout& layout() { return m_layout; }
  // Après le choix des plugins (main.cpp) : nœuds de l'organisation mis en
  // correspondance avec les apps installées (nouvelles apps rangées dans
  // leur dossier par défaut), puis accueil reconstruit.
  void refreshLayout() {
    syncLayout();
    applyExtensions();
  }
  // App (extension) d'un nœud, -1 pour un dossier.
  int nodeExtension(int node) const { return node >= 0 && node < m_layout.count ? m_nodeApp[node] : -1; }
  // L'Horloge (1re extension) commande aussi l'heure dans la barre d'état et
  // la fenêtre « Heure à vérifier ».
  bool clockEnabled() const { return extensionEnabled(0); }

  // Utilitaires qui tournent en fond.
  Stopwatch& stopwatch() { return m_stopwatch; }
  CountdownTimer& countdownTimer() { return m_timer; }
  CountdownSettings& countdownSettings() { return m_countdown; }

  // Plugins script : 8 entiers sauvegardés par plugin (index du plugin dans
  // les données externes).
  static constexpr int kPluginSlots = 8;
  int32_t* pluginStore(int plugin) { return m_pluginStore[clamp(plugin, 0, Package::kMaxPlugins - 1)]; }
  // Avant de quitter : dernière sauvegarde.
  void shutdown() { m_persistence.flush(*this); }

 private:
  enum class State : uint8_t { Launcher, Opening, InApp, Closing };
  static constexpr float kPowerFadeMs = 260.0f;
  static constexpr uint32_t kSuspendMinMs = 10;  // en deçà : le système n'a pas éteint

  static constexpr float kOpenMs = 460.0f;
  static constexpr float kCloseMs = 420.0f;
  static constexpr float kOpenSplit = 0.55f;   // part « zoom » de l'ouverture
  static constexpr float kCloseSplit = 0.35f;  // part « fondu » de la fermeture

  // zoom : 0 = taille de la tuile, 1 = plein écran.
  void drawZoom(Canvas& c, float zoom) const;
  void drawOverlays(Canvas& c, const Palette& p) const;
  bool updatePower(const Input& in, uint32_t dtMs);  // true : le reste est en pause
  void goToSleep();
  void wakeUp();
  void syncLayout();
  int placeInFolder(const char* path);  // crée la chaîne de dossiers au besoin
  bool isFolder(const App* app) const {
    return app >= &m_folderApps[0] && app < &m_folderApps[HomeLayout::kMaxFolders];
  }
  void openTimeCheck();
  bool updateTimeCheck(const Input& in, uint32_t dtMs);  // true : la fenêtre capte les touches
  void drawTimeCheck(Canvas& c, const Palette& p) const;
  void drawAlarm(Canvas& c, const Palette& p) const;

  App* const* m_apps;  // toutes les apps installées
  int m_installed;
  int m_extensionCount;
  uint64_t m_extensions = kDefaultExtensions;
  uint64_t m_extInstalled = 0;
  Package m_package;
  App* m_visible[kMaxApps];  // apps de l'accueil
  int m_count = 0;
  Stopwatch m_stopwatch;
  CountdownTimer m_timer;
  CountdownSettings m_countdown;
  int32_t m_pluginStore[Package::kMaxPlugins][kPluginSlots] = {};
  bool m_alarmOpen = false;  // « Minuteur terminé »
  float m_alarmMs = 0;
  Spring m_alarmAnim;
  bool m_timeCheckPending = false;  // Horloge réactivée avec une heure douteuse
  Library m_library;
  ThemeManager m_themes;
  Clock m_clock;
  ClockSettings m_clockSettings;
  SnakePrefs m_snakePrefs;
  GameData m_games;
  HomeLayout m_layout;
  int8_t m_nodeApp[HomeLayout::kMaxNodes] = {};
  FolderApp m_folderApps[HomeLayout::kMaxFolders];
  UiSettings m_ui;
  ScreenSaver m_saver;
  ScreenSaverSettings m_saverSettings;
  float m_idleMs = 0;  // depuis le dernier appui (écran de veille)
  BatteryMonitor m_battery;
  Persistence m_persistence;
  Launcher m_launcher;
  State m_state = State::Launcher;
  App* m_current = nullptr;
  int m_currentIndex = 0;
  float m_elapsed = 0;
  bool m_dirty = true;
  bool m_quit = false;
  bool m_wantAwake = true;      // état visé (inversé à chaque appui sur ON/OFF)
  float m_light = 1.0f;         // 1 : écran visible, 0 : noir
  bool m_backlightOff = false;  // veille effective
  bool m_fullRedraw = false;
  // Après un réveil : écran renvoyé en entier à chaque image pendant ce temps
  // (le système réinitialise l'écran au rallumage ; un envoi fait pendant
  // cette réinitialisation peut se perdre, et l'envoi partiel des lignes
  // modifiées ne le rattraperait jamais).
  float m_refreshMs = 0;
  bool m_ignoreOnOff = false;  // jusqu'au relâchement de l'appui de rallumage
  int m_powerMode = 0;
  uint8_t m_savedBacklight = 255;
  bool m_timeOpen = false;     // fenêtre « Heure à vérifier »
  Spring m_timeAnim;
  TimeEditor m_timeEditor;
  bool m_confirmOpen = false;  // fenêtre « Quitter LiteWorks ? »
  int m_confirmChoice = 0;     // 0 Annuler, 1 Quitter
  Spring m_confirmAnim;
  bool m_showStats = false;
  FirstRun m_firstRun;       // premier lancement
  int m_setupDone = 0;
  bool m_firstRunChecked = false;
  uint32_t m_frameMs = 0;
};

}  // namespace lw
