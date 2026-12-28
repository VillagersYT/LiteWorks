#include "ui/shell.h"

#include "platform/platform.h"
#include "ui/backdrop.h"

namespace lw {

Shell::Shell(App* const* apps, int count, int extensions)
    : m_apps(apps),
      m_installed(min(count, kMaxApps)),
      m_extensionCount(clamp(extensions, 0, min(count, kMaxExtensions))) {
  // Données externes : thèmes, configuration, plugins (docs/format-donnees.md).
  size_t size = 0;
  const uint8_t* data = platform::externalData(size);
  m_package.load(data, size);
  size_t themesSize = 0;
  const uint8_t* themes = m_package.themes(themesSize);
  m_library.load(themes, themesSize);
  m_extInstalled = m_package.installedBuiltins() & ((1ull << kBuiltinExtensions) - 1);
  for (int i = 0; i < m_package.pluginCount(); i++) m_extInstalled |= 1ull << (kBuiltinExtensions + i);
  if (m_package.hasDefaultBuiltins()) {
    uint64_t builtins = (1ull << kBuiltinExtensions) - 1;
    m_extensions = (m_package.defaultBuiltins() & builtins) | ~builtins;
  }
  m_themes.init(&m_library);
  m_clock.init();
  m_persistence.init(*this);  // réglages, thèmes, record, dernière heure
  if (platform::forcedExtensions() >= 0) m_extensions = (uint64_t)platform::forcedExtensions();  // tests
  m_extensions |= platform::extraExtensions();  // tests

  // Appels au noyau hors API, chacun sous surveillance de la sauvegarde (un
  // plantage pendant l'appel le désactive pour toujours) :
  // - retirer le point de retour HOME du système, pour qu'il ne puisse plus
  //   renvoyer au menu NumWorks (seule la tuile Quitter fait sortir) ;
  // - lire la batterie.
  if (m_persistence.probeBegin(*this, kProbeHomePending, kProbeHomeBad)) {
    m_persistence.probeEnd(*this, kProbeHomePending, kProbeHomeBad, platform::lockHomeKey());
  }
  if (m_persistence.probeBegin(*this, kProbeBatteryPending, kProbeBatteryBad)) {
    m_persistence.probeEnd(*this, kProbeBatteryPending, kProbeBatteryBad, platform::enableBattery());
  }

  // Heure peut-être fausse : proposer de la régler (si l'Horloge est activée).
  if (m_clock.stale() && clockEnabled()) openTimeCheck();
  m_launcher.init(m_visible, 0, &m_clock, &m_clockSettings, &m_ui, &m_battery);
  // L'accueil est construit par refreshLayout(), une fois les plugins connus.
}

void Shell::setExtensionEnabled(int i, bool on) {
  if (!extensionInstalled(i) || extensionEnabled(i) == on) return;
  m_extensions = on ? m_extensions | (1ull << i) : m_extensions & ~(1ull << i);
  if (i == 0 && on && m_clock.stale()) m_timeCheckPending = true;  // proposé au retour à l'accueil
  if (i == 0 && !on) m_timeCheckPending = false;
  applyExtensions();
}

// --- Accueil : ordre et dossiers ---------------------------------------------

// Couleur par défaut d'un dossier créé automatiquement.
static int defaultFolderColor(const char* name) {
  static const struct {
    const char* name;
    int color;
  } kKnown[] = {{"Mini-jeux", 0}, {"Réflexion", 6}, {"Arcade", 1}, {"Adresse", 3}, {"Cartes et plateau", 4}, {"Outils", 5}};
  for (const auto& k : kKnown) {
    const char* a = k.name;
    const char* b = name;
    while (*a && *a == *b) {
      a++;
      b++;
    }
    if (!*a && !*b) return k.color;
  }
  return (int)(homeKey(name) % kFolderColorCount);
}

// Dossier (créé au besoin) correspondant au chemin « A/B » ; renvoie l'index
// du dossier, ou HomeLayout::kHome si plus de place.
int Shell::placeInFolder(const char* path) {
  HomeLayout& L = m_layout;
  uint8_t container = HomeLayout::kHome;
  const char* p = path;
  while (*p) {
    char name[HomeLayout::kNameSize];
    int n = 0;
    while (*p && *p != '/') {
      if (n < HomeLayout::kNameSize - 1) name[n++] = *p;
      p++;
    }
    name[n] = 0;
    if (*p == '/') p++;
    int found = -1;
    for (int i = 0; i < L.count && found < 0; i++) {
      if (!L.nodes[i].folder || L.nodes[i].parent != container) continue;
      const char* fn = L.folders[L.nodes[i].key].name;
      int k = 0;
      while (fn[k] && fn[k] == name[k]) k++;
      if (!fn[k] && !name[k]) found = (int)L.nodes[i].key;
    }
    if (found < 0) {
      int node = L.createFolder(name, defaultFolderColor(name));
      if (node < 0) return container;
      L.nodes[node].parent = container;
      found = (int)L.nodes[node].key;
    }
    container = (uint8_t)found;
  }
  return container;
}

void Shell::syncLayout() {
  HomeLayout& L = m_layout;
  if (platform::flatHome()) L = HomeLayout{};  // tests : tout sur l'accueil, dans l'ordre
  bool used[kMaxExtensions] = {};
  // 1. Nœuds : on garde les dossiers existants et les apps installées
  //    retrouvées par leur nom ; le reste disparaît.
  int k = 0;
  for (int i = 0; i < L.count && i < HomeLayout::kMaxNodes; i++) {
    HomeLayout::Node n = L.nodes[i];
    if (n.folder) {
      if (n.key < (uint32_t)HomeLayout::kMaxFolders && L.folders[n.key].used) {
        m_nodeApp[k] = -1;
        L.nodes[k++] = n;
      }
      continue;
    }
    int app = -1;
    for (int a = 0; a < m_extensionCount && app < 0; a++) {
      if (!used[a] && extensionInstalled(a) && homeKey(m_apps[a]->name()) == n.key) app = a;
    }
    if (app < 0) continue;
    used[app] = true;
    m_nodeApp[k] = (int8_t)app;
    L.nodes[k++] = n;
  }
  L.count = k;
  // Disposition de la version 1 : les jeux à ranger dans un sous-dossier
  // (« Mini-jeux/Arcade »...) qui sont encore à la racine de « Mini-jeux »
  // y sont déplacés, une seule fois (un rangement fait à la main reste).
  if (L.version < 2) {
    for (int i = 0; i < L.count; i++) {
      int a = m_nodeApp[i];
      if (L.nodes[i].folder || a < 0) continue;
      const char* path = m_apps[a]->defaultFolder();
      if (!path) continue;
      int cut = 0;
      while (path[cut] && path[cut] != '/') cut++;
      if (!path[cut]) continue;  // pas de sous-dossier
      uint8_t parent = L.nodes[i].parent;
      if (parent == HomeLayout::kHome || L.depth(parent) != 1) continue;
      const char* fn = L.folders[parent].name;
      int j = 0;
      while (j < cut && fn[j] == path[j]) j++;
      if (j != cut || fn[j]) continue;  // pas dans le dossier racine prévu
      L.nodes[i].parent = (uint8_t)placeInFolder(path);
    }
    L.version = 2;
  }
  for (int i = 0; i < HomeLayout::kMaxFolders; i++) {
    if (L.folders[i].used && L.nodeOfFolder(i) < 0) L.folders[i].used = 0;
  }
  for (int i = 0; i < L.count; i++) {
    if (L.nodes[i].parent != HomeLayout::kHome && L.nodeOfFolder(L.nodes[i].parent) < 0) {
      L.nodes[i].parent = HomeLayout::kHome;
    }
  }
  // 2. Apps installées absentes (1re fois, nouvelle version, nouveau plugin) :
  //    les intégrées sans dossier, puis celles à ranger dans un dossier, puis
  //    les plugins.
  for (int pass = 0; pass < 3; pass++) {
    for (int a = 0; a < m_extensionCount; a++) {
      if (used[a] || !extensionInstalled(a) || L.count >= HomeLayout::kMaxNodes) continue;
      bool plugin = a >= kBuiltinExtensions;
      const char* folder = platform::flatHome() ? nullptr : m_apps[a]->defaultFolder();
      int wanted = plugin ? 2 : (folder ? 1 : 0);
      if (wanted != pass) continue;
      uint8_t parent = folder ? (uint8_t)placeInFolder(folder) : HomeLayout::kHome;
      if (L.count >= HomeLayout::kMaxNodes) break;
      // Intégrée sans dossier : sur l'accueil, juste après l'intégrée qui la
      // précède dans main.cpp (Python après Maths), sinon à la fin.
      int at = L.count;
      if (pass == 0) {
        bool found = false;
        for (int b = a - 1; b >= 0 && !found; b--) {
          for (int i = 0; i < L.count && !found; i++) {
            if (!L.nodes[i].folder && m_nodeApp[i] == b && L.nodes[i].parent == HomeLayout::kHome) {
              at = i + 1;
              found = true;
            }
          }
        }
      }
      for (int i = L.count; i > at; i--) {
        L.nodes[i] = L.nodes[i - 1];
        m_nodeApp[i] = m_nodeApp[i - 1];
      }
      HomeLayout::Node& n = L.nodes[at];
      n.key = homeKey(m_apps[a]->name());
      n.parent = parent;
      n.folder = 0;
      n.pad[0] = n.pad[1] = 0;
      m_nodeApp[at] = (int8_t)a;
      L.count++;
      used[a] = true;
    }
  }
  auto homeFolder = [&L](const char* name) {
    for (int i = 0; i < L.count; i++) {
      if (!L.nodes[i].folder || L.nodes[i].parent != HomeLayout::kHome) continue;
      const char* fn = L.folders[L.nodes[i].key].name;
      int k = 0;
      while (fn[k] && fn[k] == name[k]) k++;
      if (!fn[k] && !name[k]) return i;
    }
    return -1;
  };
  // Disposition de la version 2 : le dossier « Outils » passe avant
  // « Mini-jeux », et le Bloc-notes, sur l'accueil ou déjà dans Outils (accueil
  // neuf : rangé dans l'ordre des apps), y passe en tête. Une seule fois : un
  // rangement fait à la main ensuite reste.
  if (L.version < 3) {
    int tools = homeFolder("Outils"), games = homeFolder("Mini-jeux");
    if (tools >= 0 && games >= 0 && tools > games) tools = L.relocate(tools, games);
    if (tools >= 0) {
      uint32_t notesKey = homeKey("Bloc-notes");
      uint8_t folder = (uint8_t)L.nodes[tools].key;
      for (int i = 0; i < L.count; i++) {
        if (L.nodes[i].folder || L.nodes[i].key != notesKey) continue;
        if (L.nodes[i].parent != HomeLayout::kHome && L.nodes[i].parent != folder) continue;
        int first = -1;
        for (int j = 0; j < L.count && first < 0; j++) {
          if (j != i && L.nodes[j].parent == folder) first = j;
        }
        if (first > i) first = -1;  // déjà devant les autres apps d'Outils
        L.nodes[i].parent = folder;
        if (first >= 0) L.relocate(i, first);
        break;
      }
    }
    L.version = 3;
  }
  // Version 3 : le Chronomètre puis le Compte à rebours, s'ils sont encore
  // sur l'accueil, entrent dans « Outils », juste après le Bloc-notes (sinon
  // en tête). Une seule fois.
  if (L.version < 4) {
    int tools = homeFolder("Outils");
    if (tools >= 0) {
      uint8_t folder = (uint8_t)L.nodes[tools].key;
      uint32_t after = homeKey("Bloc-notes");
      const char* const moved[2] = {"Chronomètre", "Compte à rebours"};
      for (const char* name : moved) {
        uint32_t key = homeKey(name);
        for (int i = 0; i < L.count; i++) {
          if (L.nodes[i].folder || L.nodes[i].key != key || L.nodes[i].parent != HomeLayout::kHome) continue;
          // Juste après `after` s'il est dans Outils, sinon en tête d'Outils.
          int before = -1;
          for (int j = 0; j < L.count; j++) {
            if (L.nodes[j].parent != folder) continue;
            if (before < 0) before = j;
            if (!L.nodes[j].folder && L.nodes[j].key == after) before = j + 1;
          }
          L.nodes[i].parent = folder;
          if (before >= 0) L.relocate(i, before);
          after = key;
          break;
        }
      }
    }
    L.version = 4;
  }
  // Dossiers créés entre-temps : index des nœuds à jour.
  for (int i = 0; i < L.count; i++) {
    if (L.nodes[i].folder) m_nodeApp[i] = -1;
  }
  L.valid = 1;
}

void Shell::applyExtensions() {
  HomeLayout& L = m_layout;
  // Les nœuds ont pu être réordonnés : correspondance nœud → app refaite.
  {
    bool used[kMaxExtensions] = {};
    for (int i = 0; i < L.count; i++) {
      m_nodeApp[i] = -1;
      if (L.nodes[i].folder) continue;
      for (int a = 0; a < m_extensionCount; a++) {
        if (!used[a] && extensionInstalled(a) && homeKey(m_apps[a]->name()) == L.nodes[i].key) {
          used[a] = true;
          m_nodeApp[i] = (int8_t)a;
          break;
        }
      }
    }
  }
  for (int f = 0; f < HomeLayout::kMaxFolders; f++) {
    if (L.folders[f].used) {
      L.folders[f].name[HomeLayout::kNameSize - 1] = 0;
      m_folderApps[f].configure(L.folders[f].name, kFolderColors[clamp((int)L.folders[f].color, 0, kFolderColorCount - 1)]);
    }
  }
  // Contenu de chaque conteneur, dans l'ordre de la liste.
  App* home[kMaxApps];
  int homeCount = 0;
  for (int i = 0; i < L.count; i++) {
    App* item = nullptr;
    if (L.nodes[i].folder) {
      item = &m_folderApps[L.nodes[i].key];
    } else {
      int a = m_nodeApp[i];
      if (a < 0 || !extensionEnabled(a)) continue;
      item = m_apps[a];
    }
    uint8_t parent = L.nodes[i].parent;
    if (parent == HomeLayout::kHome) {
      if (!L.nodes[i].folder) item->embedIn(nullptr);  // ouverte depuis l'accueil
      if (homeCount < kMaxApps) home[homeCount++] = item;
    } else {
      m_folderApps[parent].add(item);
    }
  }
  // Dossiers vides (rien d'activé dedans) : masqués, du plus profond au moins.
  for (int pass = 0; pass < HomeLayout::kMaxDepth + 1; pass++) {
    for (int f = 0; f < HomeLayout::kMaxFolders; f++) {
      if (!L.folders[f].used) continue;
      FolderApp& fa = m_folderApps[f];
      int n = fa.count();
      App* keep[FolderApp::kMaxItems];
      int kept = 0;
      for (int j = 0; j < n; j++) {
        App* it = fa.item(j);
        if (isFolder(it) && static_cast<FolderApp*>(it)->count() == 0) continue;
        keep[kept++] = it;
      }
      if (kept != n) {
        fa.clear();
        for (int j = 0; j < kept; j++) fa.add(keep[j]);
      }
    }
  }
  m_count = 0;
  int currentIndex = -1;
  for (int j = 0; j < homeCount; j++) {
    App* it = home[j];
    if (isFolder(it) && static_cast<FolderApp*>(it)->count() == 0) continue;
    if (it == m_current) currentIndex = m_count;
    m_visible[m_count++] = it;
  }
  // Apps non désactivables (Paramètres, Quitter) : toujours à la fin.
  for (int i = m_extensionCount; i < m_installed && m_count < kMaxApps; i++) {
    if (m_apps[i] == m_current) currentIndex = m_count;
    m_visible[m_count++] = m_apps[i];
  }
  if (currentIndex >= 0) m_currentIndex = currentIndex;  // tuile vers laquelle refermer l'app
  m_launcher.setApps(m_visible, m_count, currentIndex >= 0 ? currentIndex : -1);
  m_launcher.setClockEnabled(clockEnabled());
  m_dirty = true;
}

void App::finish(Shell& shell) {
  if (m_doneFlag) {
    *m_doneFlag = true;
  } else {
    shell.closeApp();
  }
}

void Shell::openTimeCheck() {
  m_timeEditor.open(m_clock.now(), false);
  m_timeOpen = true;
  m_dirty = true;
}

void Shell::openApp(int index) {
  if (m_state != State::Launcher || index < 0 || index >= m_count) return;
  if (m_visible[index]->exitsLiteWorks()) {
    // Tuile « Quitter » : seule sortie de LiteWorks, après confirmation.
    m_confirmOpen = true;
    m_confirmChoice = 0;
    m_dirty = true;
    return;
  }
  m_current = m_visible[index];
  m_currentIndex = index;
  m_current->enter(*this);
  m_state = State::Opening;
  m_elapsed = 0;
  m_dirty = true;
}

void Shell::closeApp() {
  if (m_state != State::InApp) return;
  m_state = State::Closing;
  m_elapsed = 0;
  m_dirty = true;
}

// Mode « extinction réelle » (défaut) : dès l'appui, le système éteint
// vraiment la calculatrice (sans délai, pour devancer sa propre gestion de la
// touche qui, elle, ramène au menu) puis rend la main ici au rallumage.
// S'il n'a rien fait, repli immédiat sur l'écran éteint.
// Mode « écran éteint » : l'app reste active, rétroéclairage au minimum.
void Shell::goToSleep() {
  // Écran de veille : quitté d'abord (rend la lumière normale, gardée ensuite).
  if (m_saver.active()) {
    m_saver.stop();
    m_fullRedraw = true;
  }
  m_idleMs = 0;
  if (!m_backlightOff) {
    m_savedBacklight = platform::backlight();
    if (m_savedBacklight == 0) m_savedBacklight = 255;
  }
  if (m_powerMode == 0) {
    // Aucun délai avant systemSuspend : le système ne voit l'appui ON/OFF que
    // si la touche est encore enfoncée quand on lui demande un événement.
    // Essayé : un fondu de 220 ms ici faisait rater l'extinction des appuis
    // brefs (repli sur « écran éteint » une fois sur deux).
    m_persistence.noteSleepAttempt(*this);  // enregistré avant de s'éteindre
    uint32_t start = platform::millis();
    platform::systemSuspend();
    // Sans extinction, l'appel revient aussitôt ; avec, il a au moins attendu
    // le relâchement de la touche et réinitialisé le matériel.
    bool suspended = platform::millis() - start >= kSuspendMinMs;
    m_persistence.noteSleepResult(suspended);
    if (suspended) {
      m_light = 0;  // l'app réapparaît en fondu
      m_wantAwake = true;
      m_fullRedraw = true;
      // Écran noir, lumière coupée, jusqu'à ce qu'il affiche vraiment ce qu'on
      // lui envoie : sa mémoire peut contenir n'importe quoi au rallumage.
      // Remplissage direct et relecture toutes les 2 ms (3 relectures justes
      // d'affilée, 1,5 s au plus) : la lumière revient dès que possible, puis
      // le fondu habituel commence.
      platform::setBacklight(0);
      uint32_t t0 = platform::millis();
      int ok = 0;
      while (platform::millis() - t0 < 1500) {
        platform::fillScreen(0x0000);
        ok = platform::displayResponds() ? ok + 1 : 0;
        if (ok >= 3) break;
        platform::sleepMs(2);
      }
      platform::fillScreen(0x0000);  // efface le motif de relecture
      m_persistence.noteWake(platform::millis() - t0);
      platform::setBacklight(m_savedBacklight);
      // L'écran est vérifié : un court renvoi complet suffit (le fondu
      // repeint de toute façon chaque ligne).
      m_refreshMs = 300.0f;
      m_ignoreOnOff = true;
      // Le compteur du système s'arrête pendant l'extinction : l'heure retarde.
      if (!m_clock.hasWallClock()) {
        m_clock.setStale(true);
        if (clockEnabled()) openTimeCheck();
      }
      return;
    }
  } else {
    m_persistence.flush(*this);
  }
  m_wantAwake = false;  // écran éteint (choisi, ou repli)
}

void Shell::wakeUp() {
  m_wantAwake = true;
  m_refreshMs = 400.0f;  // écran éteint : renvoyé en entier aussi, par précaution
  if (m_backlightOff) {
    platform::setBacklight(m_savedBacklight);
    m_backlightOff = false;
  }
}

// Chaque appui sur ON/OFF inverse l'état, à tout moment (même en plein
// fondu) : aucun appui n'est perdu, l'écran finit toujours dans l'état voulu.
bool Shell::updatePower(const Input& in, uint32_t dtMs) {
  if (m_refreshMs > 0) {
    m_refreshMs -= (float)dtMs;
    m_fullRedraw = true;
    m_dirty = true;
  }
  // L'appui qui a rallumé la calculatrice ne doit pas la rééteindre.
  if (m_ignoreOnOff && !in.down(Key::OnOff)) m_ignoreOnOff = false;
  if (in.pressed(Key::OnOff) && !m_ignoreOnOff) {
    if (m_wantAwake && m_state == State::InApp && m_current->playing()) {
      // Partie en cours : ON/OFF met en pause au lieu d'éteindre ; un 2e
      // appui, depuis la pause, éteint.
      m_current->pause();
    } else if (m_wantAwake) {
      goToSleep();
    } else {
      wakeUp();
    }
    m_dirty = true;
  }

  float target = m_wantAwake ? 1.0f : 0.0f;
  if (m_light != target) {
    float step = (float)dtMs / kPowerFadeMs;
    m_light = m_light < target ? min(target, m_light + step) : max(target, m_light - step);
    m_dirty = true;
  } else if (!m_wantAwake && !m_backlightOff) {
    // L'image noire vient d'être affichée : on coupe le rétroéclairage.
    platform::setBacklight(0);
    m_backlightOff = true;
  }
  return m_light < 1.0f;  // le reste de l'interface attend pendant la veille
}

void Shell::update(const Input& in, uint32_t dtMs) {
  // Fin du minuteur : la fenêtre s'ouvre partout, et rallume l'écran s'il
  // était seulement éteint.
  if (m_timer.update(platform::millis())) {
    if (m_saver.active()) {
      m_saver.stop();
      m_fullRedraw = true;
    }
    m_alarmOpen = true;
    m_alarmMs = 0;
    if (!m_wantAwake) wakeUp();
    m_dirty = true;
  }
  if (updatePower(in, dtMs)) return;
  m_persistence.update(*this, dtMs);
  m_battery.update(dtMs);

  // Premier lancement : animation de démarrage puis assistant, une seule fois
  // (seulement si la sauvegarde fonctionne, sinon il reviendrait à chaque
  // lancement). Les plugins sont connus à la 1re image, d'où ce test ici.
  if (!m_firstRunChecked) {
    m_firstRunChecked = true;
    if (!m_setupDone && m_persistence.status() == Persistence::Status::Active && platform::firstRunAllowed()) {
      m_firstRun.start(*this);
    }
  }
  if (m_firstRun.active()) {
    if (m_firstRun.update(*this, in, dtMs)) m_dirty = true;
    if (m_firstRun.finished()) {
      m_setupDone = 1;
      m_persistence.flush(*this);  // réglages choisis enregistrés tout de suite
      m_launcher.init(m_visible, m_count, &m_clock, &m_clockSettings, &m_ui, &m_battery);  // intro de l'accueil
      m_dirty = true;
    }
    return;
  }

  // Écran de veille : une touche le quitte (et n'est pas transmise à l'app).
  if (m_saver.active()) {
    if (in.any()) {
      m_saver.stop();
      m_idleMs = 0;
      m_fullRedraw = true;
      m_dirty = true;
      return;
    }
    if (m_saver.update(dtMs, m_saverSettings, clockEnabled(), m_clock.now(), m_clockSettings)) m_dirty = true;
    return;
  }
  {
    // Inactivité : pas pendant une partie, une fenêtre ou une transition.
    bool blocked = m_alarmOpen || !m_wantAwake || m_state == State::Opening || m_state == State::Closing ||
                   (m_state == State::InApp && m_current->playing());
    if (in.any() || blocked) m_idleMs = 0;
    else m_idleMs += (float)dtMs;
    uint32_t delay = saverDelayMs(m_saverSettings.delay);
    if (delay && m_idleMs >= (float)delay) {
      startScreensaver();
      return;
    }
  }

  // « Minuteur terminé » : prioritaire, OK / Retour / HOME l'arrêtent.
  m_alarmAnim.target = m_alarmOpen ? 1.0f : 0.0f;
  if (m_alarmAnim.step((float)dtMs * 0.001f)) m_dirty = true;
  if (m_alarmOpen) {
    m_alarmMs += (float)dtMs;
    m_dirty = true;  // pulsation
    if (in.confirm() || in.pressed(Key::Back) || in.pressed(Key::Home)) {
      m_alarmOpen = false;
      m_timer.stopRinging();
    }
    return;
  }

  if (m_timeCheckPending && m_state == State::Launcher) {
    m_timeCheckPending = false;
    openTimeCheck();
  }

  // Fenêtre « Heure à vérifier » : prioritaire, capte les touches.
  m_timeAnim.target = m_timeOpen ? 1.0f : 0.0f;
  if (m_timeAnim.step((float)dtMs * 0.001f)) m_dirty = true;
  if (m_timeOpen) {
    if (updateTimeCheck(in, dtMs)) return;
  }

  // Fenêtre « Quitter LiteWorks ? » : elle capte toutes les touches.
  m_confirmAnim.target = m_confirmOpen ? 1.0f : 0.0f;
  if (m_confirmAnim.step((float)dtMs * 0.001f)) m_dirty = true;
  if (m_confirmOpen) {
    if (in.confirm() && m_confirmChoice == 1) {
      m_quit = true;
      return;
    }
    if (in.pressed(Key::Back) || in.pressed(Key::Home) || in.confirm()) m_confirmOpen = false;
    if (in.pressed(Key::Left)) m_confirmChoice = 0;
    if (in.pressed(Key::Right)) m_confirmChoice = 1;
    if (in.any()) m_dirty = true;
    return;
  }

  // HOME ne fait jamais sortir de LiteWorks (seule la tuile « Quitter » le
  // peut) : depuis une app, retour à l'accueil — sauf en pleine partie, pour
  // éviter les fausses manipulations ; depuis l'accueil, retour à la 1re app.
  if (in.pressed(Key::Home)) {
    if (m_state == State::InApp && !m_current->blocksHome()) {
      closeApp();
      m_dirty = true;
      return;
    }
    if (m_state == State::Launcher) m_launcher.goToFirst();
  }
  if (in.pressed(Key::XNT) && !(m_state == State::InApp && m_current->usesXnt())) {
    m_showStats = !m_showStats;
    m_dirty = true;
  }
  if (m_themes.update(dtMs)) m_dirty = true;

  switch (m_state) {
    case State::Launcher:
      if (m_launcher.update(in, dtMs, *this)) m_dirty = true;
      break;
    case State::Opening:
      m_elapsed += (float)dtMs;
      if (m_elapsed >= kOpenMs * animScale()) m_state = State::InApp;
      m_dirty = true;
      break;
    case State::InApp:
      // Partie en cours : Retour met en pause (une fois) au lieu de quitter.
      if (in.pressed(Key::Back) && m_current->playing()) {
        m_current->pause();
        m_dirty = true;
        break;
      }
      if (m_current->update(*this, in, dtMs)) m_dirty = true;
      break;
    case State::Closing:
      m_elapsed += (float)dtMs;
      if (m_elapsed >= kCloseMs * animScale()) {
        m_state = State::Launcher;
        m_current = nullptr;
      }
      m_dirty = true;
      break;
  }
}

void Shell::drawZoom(Canvas& c, float zoom) const {
  RectF from = m_launcher.tileRect(m_currentIndex);
  RectF r = lerp(from, RectF{0, 0, (float)kScreenWidth, (float)kScreenHeight}, zoom);
  float radius = lerp(from.w * Launcher::kTileRadiusRatio, 0.0f, zoom);
  c.fillRoundRect(r.x, r.y, r.w, r.h, radius, m_current->tint());
  float iconSize = lerp(from.w * 0.5f, 130.0f, zoom);
  m_current->drawIcon(c, r.x + r.w * 0.5f, r.y + r.h * 0.5f, iconSize, alpha(1.0f - zoom * 1.2f));
}

void Shell::startScreensaver() {
  if (m_saver.active()) return;
  m_saver.start(platform::backlight(), platform::random());
  m_idleMs = 0;
  m_fullRedraw = true;
  m_dirty = true;
}

void Shell::draw(Canvas& c) {
  const Palette& p = m_themes.palette();
  c.setFont(p.font);
  c.setTextShadow(p.textShadow);
  if (m_saver.active()) {
    m_saver.draw(c, p, m_saverSettings, m_clock.now(), m_clockSettings, clockEnabled());
    return;
  }
  if (m_firstRun.active()) {
    m_firstRun.draw(c, p);
    return;
  }
  switch (m_state) {
    case State::Launcher:
      m_launcher.draw(c, p);
      break;
    case State::InApp:
      m_current->draw(c, p);
      break;
    case State::Opening: {
      float k = m_elapsed / (kOpenMs * animScale());
      if (k < kOpenSplit) {
        m_launcher.draw(c, p);
        drawZoom(c, easeInOutCubic(k / kOpenSplit));
      } else {
        m_current->draw(c, p);
        float veil = 1.0f - easeOutCubic((k - kOpenSplit) / (1.0f - kOpenSplit));
        c.fillRect(0, 0, kScreenWidth, kScreenHeight, m_current->tint(), alpha(veil));
      }
      break;
    }
    case State::Closing: {
      float k = m_elapsed / (kCloseMs * animScale());
      if (k < kCloseSplit) {
        m_current->draw(c, p);
        c.fillRect(0, 0, kScreenWidth, kScreenHeight, m_current->tint(), alpha(easeInOutCubic(k / kCloseSplit)));
      } else {
        m_launcher.draw(c, p);
        drawZoom(c, 1.0f - easeInOutCubic((k - kCloseSplit) / (1.0f - kCloseSplit)));
      }
      break;
    }
  }
  drawOverlays(c, p);
}

// Réglage en cases (TimeEditor) : OK règle l'horloge, Retour (ou HOME)
// remet à plus tard — l'heure reste alors marquée « ? ».
bool Shell::updateTimeCheck(const Input& in, uint32_t dtMs) {
  bool redraw = false;
  TimeEditor::Result r = in.pressed(Key::Home) ? TimeEditor::Result::Cancelled
                                               : m_timeEditor.update(in, dtMs, redraw);
  if (r == TimeEditor::Result::Validated) {
    DateTime t = m_timeEditor.value();
    DateTime now = m_clock.now();  // la date n'est pas modifiée ici
    t.year = now.year;
    t.month = now.month;
    t.day = now.day;
    m_clock.set(t);
    m_timeOpen = false;
  } else if (r == TimeEditor::Result::Cancelled) {
    m_timeOpen = false;
  }
  if (redraw || r != TimeEditor::Result::None) m_dirty = true;
  return true;
}

void Shell::drawTimeCheck(Canvas& c, const Palette& p) const {
  float e = m_timeAnim.value;
  if (e <= 0.01f) return;
  float o = saturate(e);
  c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, alpha(o * 0.45f));
  float scale = lerp(0.9f, 1.0f, e);
  float w = 276 * scale, h = 176 * scale, x = 160 - w * 0.5f, y = 120 - h * 0.5f;
  drawGlass(c, p, x, y, w, h, 16, o);
  c.fillRoundRect(x, y, w, h, 16, p.surface, alpha(o * 0.5f));
  int ty = (int)(y + 12 * scale);
  c.drawTextCentered("Heure à vérifier", 160, ty, 2, p.text, alpha(o));
  c.drawTextCentered("Elle a pu prendre du retard.", 160, ty + 20, 1, p.textDim, alpha(o));
  int used = m_timeEditor.draw(c, p, 160, ty + 36, o);
  c.drawTextCentered("←→ case   ↑↓ valeur   0-9 saisir", 160, ty + 36 + used, 1, p.text, alpha(o));
  c.drawTextCentered("OK : valider   Retour : plus tard", 160, ty + 50 + used, 1, p.textDim, alpha(o));
}

static void appendNumber(char*& q, uint32_t v) {
  char d[10];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0);
  while (n > 0) *q++ = d[--n];
}

// « Minuteur terminé » : carte avec un sablier qui pulse.
void Shell::drawAlarm(Canvas& c, const Palette& p) const {
  float e = m_alarmAnim.value;
  if (e <= 0.01f) return;
  float o = saturate(e);
  float pulse = 0.5f + 0.5f * fsin(m_alarmMs * 0.009f);
  c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, alpha(o * (0.4f + 0.15f * pulse)));
  float scale = lerp(0.9f, 1.0f, e);
  float w = 250 * scale, h = 150 * scale, x = 160 - w * 0.5f, y = 120 - h * 0.5f;
  drawGlass(c, p, x, y, w, h, 16, o);
  c.fillRoundRect(x, y, w, h, 16, p.surface, alpha(o * 0.5f));
  Color orange = toColor(0xF97316);
  float r = (26 + 4 * pulse) * scale, cy = y + 42 * scale;
  c.fillCircle(160, cy, r + 6 * pulse, orange, alpha(o * 0.25f));
  c.fillCircle(160, cy, r, orange, alpha(o));
  // Sablier blanc.
  float hw = 9 * scale, hh = 11 * scale, t = 1.6f * scale;
  c.fillCapsule(160 - hw - 2, cy - hh, 160 + hw + 2, cy - hh, t, 0xFFFF, alpha(o));
  c.fillCapsule(160 - hw - 2, cy + hh, 160 + hw + 2, cy + hh, t, 0xFFFF, alpha(o));
  c.fillCapsule(160 - hw, cy - hh, 160 + hw, cy + hh, t, 0xFFFF, alpha(o));
  c.fillCapsule(160 + hw, cy - hh, 160 - hw, cy + hh, t, 0xFFFF, alpha(o));
  int ty = (int)(y + 80 * scale);
  c.drawTextCentered("Minuteur terminé", 160, ty, 2, p.text, alpha(o));
  c.drawTextCentered("OK : arrêter", 160, ty + 26, 1, p.textDim, alpha(o));
}

void Shell::drawOverlays(Canvas& c, const Palette& p) const {
  drawTimeCheck(c, p);
  drawAlarm(c, p);

  // Fenêtre de confirmation : voile sombre, carte qui grandit légèrement.
  float e = m_confirmAnim.value;
  if (e > 0.01f) {
    float o = saturate(e);
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, alpha(o * 0.45f));
    float scale = lerp(0.9f, 1.0f, e);
    float w = 264 * scale, h = 118 * scale, x = 160 - w * 0.5f, y = 120 - h * 0.5f;
    drawGlass(c, p, x, y, w, h, 16, o);
    c.fillRoundRect(x, y, w, h, 16, p.surface, alpha(o * 0.5f));
    int ty = (int)(y + 16 * scale);
    c.drawTextCentered("Quitter LiteWorks ?", 160, ty, 2, p.text, alpha(o));
    c.drawTextCentered("Retour au menu de la calculatrice.", 160, ty + 24, 1, p.textDim, alpha(o));
    static const char* const kLabels[2] = {"Annuler", "Quitter"};
    for (int i = 0; i < 2; i++) {
      float bx = 160 + (i == 0 ? -114.0f : 6.0f) * scale, by = y + h - 42 * scale;
      float bw = 108 * scale, bh = 28 * scale;
      bool selected = i == m_confirmChoice;
      if (selected) {
        c.fillRoundRect(bx, by, bw, bh, bh * 0.5f, p.accent, alpha(o));
      } else {
        c.strokeRoundRect(bx, by, bw, bh, bh * 0.5f, 1.5f, p.textDim, alpha(o * 0.8f));
      }
      c.drawTextCentered(kLabels[i], (int)(bx + bw * 0.5f), (int)(by + bh * 0.5f - 4), 1,
                         selected ? toColor(0x101010) : p.text, alpha(o));
    }
  }

  // Compteur de performance (touche x,n,t) : durée de la dernière image.
  if (m_showStats) {
    char text[24];
    char* q = text;
    appendNumber(q, m_frameMs);
    const char* unit = " ms/image";
    while (*unit) *q++ = *unit++;
    *q = 0;
    c.fillRoundRect(4, 224, (float)Canvas::textWidth(text, 1) + 10, 13, 4, 0x0000, 170);
    c.drawText(text, 9, 227, 1, 0xFFFF);
  }

  // Mise en veille : fondu au noir.
  if (m_light < 1.0f) {
    c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, alpha(easeInOutCubic(1.0f - m_light)));
  }
}

}  // namespace lw
