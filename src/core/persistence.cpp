#include "core/persistence.h"

#include <stddef.h>
#include <string.h>

#include "core/record_store.h"
#include "platform/platform.h"
#include "ui/shell.h"

namespace lw {

static const char kFileName[] = "liteworks.sav";
static const char kGamesFileName[] = "lwgames.sav";
static const char kLayoutFileName[] = "lwhome.sav";
static constexpr uint32_t kVersion = 1;
// Disposition du masque des extensions dans SaveData::extLayout :
// 100 + nombre d'intégrées pour la disposition actuelle ; en dessous, ancienne
// disposition (jusqu'à 30 intégrées, avec Horloge, Minuteur, Chronomètre et
// Compte à rebours séparés).
static constexpr int kExtLayoutCurrent = 100;
static constexpr float kCheckPeriodMs = 1000.0f;   // recherche de changements
// Partie comparée pour décider d'une réécriture (tout sauf l'en-tête et
// l'ancien horodatage).
static constexpr size_t kComparedOffset = offsetof(SaveData, snake);
static constexpr size_t kComparedEnd = offsetof(SaveData, bootMillis);
// Deuxième partie comparée : les ajouts placés après bootMillis.
static constexpr size_t kCompared2Offset = offsetof(SaveData, uiValid);
static constexpr size_t kCompared2End = sizeof(SaveData);

static_assert(sizeof(SaveData) <= Persistence::kRecordSize, "liteworks.sav : enregistrement trop petit");
static_assert(sizeof(GameData) <= Persistence::kGamesRecordSize, "lwgames.sav : enregistrement trop petit");
static_assert(sizeof(HomeLayout) <= Persistence::kLayoutRecordSize, "lwhome.sav : enregistrement trop petit");

void Persistence::init(Shell& shell) {
  platform::FileSpace space;
  bool found = platform::fileSpace(space);
  m_model = space.model;
  m_status = Status::Unavailable;
  if (!found) return;
  RecordStore store(space.base, space.size);
  if (!store.valid()) return;
  m_base = space.base;
  m_size = space.size;

  loadGames(shell);
  loadLayout(shell);
  size_t length = 0;
  const uint8_t* data = store.find(kFileName, length);
  if (!data) {
    // Pas encore de liteworks.sav : on le crée d'office (l'espace est reconnu).
    m_status = Status::Disabled;
    enable(shell);
    return;
  }
  m_status = Status::Active;
  SaveData saved;
  if (length >= sizeof(SaveData)) {
    memcpy(&saved, data, sizeof(SaveData));
    if (memcmp(saved.magic, "LWS1", 4) == 0 && saved.version == kVersion) apply(shell, saved);
  }
}

uint32_t Persistence::used() const {
  if (!m_base) return 0;
  return RecordStore(m_base, m_size).used();
}

void Persistence::snapshot(Shell& shell, SaveData& out) const {
  out = SaveData{};  // tout à zéro (la structure n'a pas d'octets de remplissage)
  memcpy(out.magic, "LWS1", 4);
  out.version = kVersion;
  out.snake = shell.snakePrefs();
  out.powerMode = shell.powerMode();
  out.power = m_power;
  out.bootMillis = platform::millis();
  out.uiValid = 1;
  out.ui = shell.uiSettings();
  out.hiddenThemes = shell.themes().hiddenMask();
  out.probes = m_probes;
  out.extValid = 1;
  out.extensions = (uint32_t)shell.extensionMask();
  out.extensionsHigh = (uint32_t)(shell.extensionMask() >> 32);
  out.extLayout = kExtLayoutCurrent + Shell::kBuiltinExtensions;
  out.setupDone = shell.setupDone();
  out.wake = m_wake;
  out.saverValid = 1;
  out.saver = shell.saverSettings();
  out.pluginValid = 1;
  for (int p = 0; p < 8; p++) {
    for (int k = 0; k < Shell::kPluginSlots && k < 8; k++) out.pluginStore[p][k] = shell.pluginStore(p)[k];
  }

  const ThemeManager& themes = shell.themes();
  const Theme& current = themes.theme(themes.index());
  memcpy(out.themeName, current.name, sizeof(out.themeName));
  out.themeKind = current.custom;
  out.themeCount = 0;
  for (int i = 0; i < themes.count(); i++) {
    const Theme& t = themes.theme(i);
    if (t.edited || t.custom == 2) out.themes[out.themeCount++] = t;
  }
}

void Persistence::apply(Shell& shell, const SaveData& data) {
  shell.snakePrefs() = data.snake;
  shell.powerMode() = clamp((int)data.powerMode, 0, 1);
  if (data.uiValid) shell.uiSettings() = data.ui;
  shell.setupDone() = data.setupDone;
  m_wake = data.wake;
  if (data.saverValid) {
    ScreenSaverSettings& s = shell.saverSettings();
    s = data.saver;
    s.delay = clamp(s.delay, 0, kSaverDelayCount - 1);
    if (s.style != 0 && s.style != 1) s.style = 0;  // ancien style Horloge : Logo
    s.brightness = clamp(s.brightness, 0, 100);
    s.offAfter = clamp(s.offAfter, 0, kSaverOffCount - 1);
  }
  if (data.extValid) {
    // Masque sur 64 bits (bits 32-63 absents des sauvegardes d'avant 26 intégrées).
    uint64_t mask = data.extensions;
    if (data.extLayout >= kExtLayoutCurrent) {
      // Disposition actuelle : bits 32-63 dans extensionsHigh.
      mask |= (uint64_t)data.extensionsHigh << 32;
    } else {
      // Ancienne disposition (jusqu'à 30 intégrées) : la reconstruire, puis
      // la convertir vers la nouvelle (27 intégrées : Maths en tête, app
      // Temps unique à la place du Minuteur et du Chronomètre, les autres
      // dans le nouvel ordre).
      constexpr int kLegacyCount = 30;
      int old = data.extLayout > 0 ? data.extLayout : 6;
      if (old >= 26) mask |= (uint64_t)data.extensionsHigh << 32;
      if (old < kLegacyCount) {
        // Nouvelles intégrées de l'époque (jeux, Python, Outils) : activées,
        // plugins décalés.
        uint64_t low = mask & ((1ull << old) - 1);
        uint64_t plugins = (mask >> old) & ((1ull << Package::kMaxPlugins) - 1);
        uint64_t added = ((1ull << kLegacyCount) - 1) & ~((1ull << old) - 1);
        mask = low | added | (plugins << kLegacyCount);
      }
      uint64_t mapped = 0;
      auto keep = [&](int from, int to) {
        if ((mask >> from) & 1ull) mapped |= 1ull << to;
      };
      // Temps (nouveau bit 1) : activée si le Minuteur (bit 3) ou le
      // Chronomètre (bit 2) l'était. Les anciens horloge (bit 0) et compte à
      // rebours (bit 4) ont disparu.
      if (mask & ((1ull << 2) | (1ull << 3))) mapped |= 1ull << Shell::kTimeExtension;
      keep(5, 0);   // Maths
      keep(26, 2);  // Python
      keep(1, 3);   // Snake
      keep(6, 4);   // Échecs
      keep(7, 5);   // Puissance 4
      keep(8, 6);   // 2048
      keep(9, 7);   // Démineur
      for (int i = 0; i < 16; i++) keep(10 + i, 8 + i);  // mini-jeux
      keep(27, 24);                                        // Bloc-notes
      keep(28, 25);                                        // Fiches
      keep(29, 26);                                        // Convertisseur
      for (int p = 0; p < Package::kMaxPlugins; p++) keep(kLegacyCount + p, Shell::kBuiltinExtensions + p);
      mask = mapped;
    }
    shell.extensionMask() = mask;
  }
  if (data.pluginValid) {
    for (int p = 0; p < 8; p++) {
      for (int k = 0; k < Shell::kPluginSlots && k < 8; k++) shell.pluginStore(p)[k] = data.pluginStore[p][k];
    }
  }

  // Un essai d'appel au noyau resté « en cours » : l'app a planté pendant
  // l'appel. On ne le retentera plus.
  m_probes = data.probes;
  if (m_probes & kProbeHomePending) m_probes = (m_probes & ~kProbeHomePending) | kProbeHomeBad;
  if (m_probes & kProbeBatteryPending) m_probes = (m_probes & ~kProbeBatteryPending) | kProbeBatteryBad;

  uint32_t nowMillis = platform::millis();
  m_power = data.power;
  if (m_power.pending) {
    m_power.pending = 0;
    m_power.interrupted++;
    if (nowMillis < data.bootMillis) m_power.rebooted++;
  }

  ThemeManager& themes = shell.themes();
  int wallpapers = themes.library().wallpaperCount();
  for (int i = 0; i < data.themeCount && i < ThemeManager::kMaxThemes; i++) {
    Theme t = data.themes[i];
    t.name[sizeof(t.name) - 1] = 0;
    if (t.wallpaper >= wallpapers) t.wallpaper = -1;
    if (t.custom == 2) {
      themes.add(t);
    } else {
      int index = themes.find(t.name, t.custom);
      if (index < 0) continue;  // thème disparu (fichier .ini retiré)
      t.source = themes.theme(index).source;
      themes.edit(index) = t;
    }
  }
  themes.applyHidden(data.hiddenThemes);
  char name[20];
  memcpy(name, data.themeName, sizeof(name));
  name[sizeof(name) - 1] = 0;
  int current = themes.find(name, data.themeKind);
  if (current >= 0) themes.select(current);
  themes.refresh();
}

// Jeux : fichier à part (lwgames.sav), lu tel quel s'il porte la bonne signature.
void Persistence::loadGames(Shell& shell) {
  RecordStore store(m_base, m_size);
  size_t length = 0;
  const uint8_t* data = store.find(kGamesFileName, length);
  if (!data || length < sizeof(GameData)) return;
  GameData saved;
  memcpy(&saved, data, sizeof(GameData));
  if (memcmp(saved.magic, "LWG1", 4) != 0) return;
  if (saved.version == 1) {
    // v2 : « 1 vie » ajouté aux choix de vies et « 3 points » à Pong, en tête
    // des listes : décaler les anciens indices (0 = 3 vies -> 1, etc.).
    saved.mini.breakoutLives = saved.mini.breakoutLives ? 2 : 1;
    saved.mini2.asteroLives = saved.mini2.asteroLives ? 2 : 1;
    saved.mini.pongPoints = clamp(saved.mini.pongPoints, 0, 2) + 1;
    saved.version = 2;
  } else if (saved.version != 2) {
    return;
  }
  // Sauvegarde d'avant les mini-jeux : leur partie est à zéro.
  if (!saved.mini.valid) saved.mini = MiniGamesData{};
  if (!saved.mini2.valid) saved.mini2 = MiniGames2Data{};
  shell.games() = saved;
}

// Organisation de l'accueil : fichier à part (lwhome.sav).
void Persistence::loadLayout(Shell& shell) {
  RecordStore store(m_base, m_size);
  size_t length = 0;
  const uint8_t* data = store.find(kLayoutFileName, length);
  if (!data || length < sizeof(HomeLayout)) return;
  HomeLayout saved;
  memcpy(&saved, data, sizeof(HomeLayout));
  if (memcmp(saved.magic, "LWH1", 4) != 0 || saved.version < 1 || saved.version > 5 || !saved.valid) return;
  if (saved.count < 0 || saved.count > HomeLayout::kMaxNodes) return;
  shell.layout() = saved;
}

bool Persistence::saveLayout(Shell& shell) {
  RecordStore store(m_base, m_size);
  size_t length = 0;
  const uint8_t* stored = store.find(kLayoutFileName, length);
  const HomeLayout& layout = shell.layout();
  if (!layout.valid) return true;
  if (stored && length == kLayoutRecordSize && memcmp(stored, &layout, sizeof(HomeLayout)) == 0) return true;
  uint8_t* target = store.reserve(kLayoutFileName, kLayoutRecordSize);
  if (!target) return false;
  memcpy(target, &layout, sizeof(HomeLayout));
  memset(target + sizeof(HomeLayout), 0, kLayoutRecordSize - sizeof(HomeLayout));
  platform::fileSpaceChanged();
  return true;
}

bool Persistence::saveGames(Shell& shell) {
  RecordStore store(m_base, m_size);
  size_t length = 0;
  const uint8_t* stored = store.find(kGamesFileName, length);
  const GameData& games = shell.games();
  if (stored && length == kGamesRecordSize && memcmp(stored, &games, sizeof(GameData)) == 0) return true;
  uint8_t* target = store.reserve(kGamesFileName, kGamesRecordSize);
  if (!target) return false;
  memcpy(target, &games, sizeof(GameData));
  memset(target + sizeof(GameData), 0, kGamesRecordSize - sizeof(GameData));
  platform::fileSpaceChanged();
  return true;
}

bool Persistence::save(Shell& shell, bool force) {
  if (m_status != Status::Active) return false;
  saveGames(shell);
  saveLayout(shell);
  RecordStore store(m_base, m_size);
  SaveData data;
  snapshot(shell, data);
  size_t length = 0;
  const uint8_t* stored = store.find(kFileName, length);
  const uint8_t* fresh = (const uint8_t*)&data;
  bool changed = !stored || length != kRecordSize ||
                 memcmp(stored + kComparedOffset, fresh + kComparedOffset, kComparedEnd - kComparedOffset) != 0 ||
                 memcmp(stored + kCompared2Offset, fresh + kCompared2Offset, kCompared2End - kCompared2Offset) != 0;
  if (!changed && !force) return true;
  uint8_t* target = store.reserve(kFileName, kRecordSize);
  if (!target) return false;
  memcpy(target, &data, sizeof(SaveData));
  memset(target + sizeof(SaveData), 0, kRecordSize - sizeof(SaveData));
  platform::fileSpaceChanged();
  return true;
}

void Persistence::update(Shell& shell, uint32_t dtMs) {
  if (m_status != Status::Active) return;
  m_sinceCheckMs += (float)dtMs;
  if (m_sinceCheckMs < kCheckPeriodMs) return;
  m_sinceCheckMs = 0;
  save(shell, false);
}

void Persistence::flush(Shell& shell) { save(shell, true); }

const uint8_t* Persistence::readRecord(const char* name, size_t& length) const {
  length = 0;
  if (m_status != Status::Active) return nullptr;
  return RecordStore(m_base, m_size).find(name, length);
}

bool Persistence::writeRecord(const char* name, const uint8_t* data, size_t length) {
  if (m_status != Status::Active) return false;
  RecordStore store(m_base, m_size);
  size_t old = 0;
  const uint8_t* stored = store.find(name, old);
  if (stored && old == length && memcmp(stored, data, length) == 0) return true;
  uint8_t* target = store.reserve(name, length);
  if (!target) return false;
  memcpy(target, data, length);
  platform::fileSpaceChanged();
  return true;
}

void Persistence::noteSleepAttempt(Shell& shell) {
  m_power.attempts++;
  m_power.pending = 1;
  save(shell, true);
}

void Persistence::noteSleepResult(bool suspended) {
  m_power.pending = 0;
  if (suspended) {
    m_power.suspended++;
  } else {
    m_power.noEffect++;
  }
}

bool Persistence::probeBegin(Shell& shell, uint32_t pendingBit, uint32_t badBit) {
  // Sans sauvegarde, impossible de détecter un plantage : on ne tente rien.
  if (m_status != Status::Active || (m_probes & badBit)) return false;
  m_probes |= pendingBit;
  return save(shell, true);
}

void Persistence::probeEnd(Shell& shell, uint32_t pendingBit, uint32_t badBit, bool ok) {
  m_probes &= ~pendingBit;
  if (!ok) m_probes |= badBit;
  save(shell, true);
}

bool Persistence::enable(Shell& shell) {
  if (m_status != Status::Disabled) return m_status == Status::Active;
  m_status = Status::Active;
  if (!save(shell, true)) {
    m_status = Status::Disabled;
    return false;
  }
  return true;
}

}  // namespace lw
