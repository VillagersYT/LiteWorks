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
static constexpr float kCheckPeriodMs = 1000.0f;   // recherche de changements
static constexpr float kTimeSavePeriodMs = 60000.0f;  // l'heure, une fois par minute
// Partie comparée pour décider d'une réécriture (tout sauf l'en-tête et l'heure).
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
  int64_t now = shell.clock().epochMs();
  out.timeLow = (uint32_t)(now & 0xFFFFFFFF);
  out.timeHigh = (uint32_t)((uint64_t)now >> 32);
  out.snake = shell.snakePrefs();
  out.clock = shell.clockSettings();
  out.powerMode = shell.powerMode();
  out.power = m_power;
  out.timeStale = shell.clock().stale() ? 1 : 0;
  out.bootMillis = platform::millis();
  out.uiValid = 1;
  out.ui = shell.uiSettings();
  out.hiddenThemes = shell.themes().hiddenMask();
  out.probes = m_probes;
  out.extValid = 1;
  out.extensions = (uint32_t)shell.extensionMask();
  out.extensionsHigh = (uint32_t)(shell.extensionMask() >> 32);
  out.extLayout = Shell::kBuiltinExtensions;
  out.setupDone = shell.setupDone();
  out.wake = m_wake;
  out.saverValid = 1;
  out.saver = shell.saverSettings();
  out.countdownLow = shell.countdownSettings().targetLow;
  out.countdownHigh = shell.countdownSettings().targetHigh;
  out.countdownLabel = shell.countdownSettings().label;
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
  shell.clockSettings() = data.clock;
  shell.powerMode() = clamp((int)data.powerMode, 0, 1);
  if (data.uiValid) shell.uiSettings() = data.ui;
  shell.setupDone() = data.setupDone;
  m_wake = data.wake;
  if (data.saverValid) {
    ScreenSaverSettings& s = shell.saverSettings();
    s = data.saver;
    s.delay = clamp(s.delay, 0, kSaverDelayCount - 1);
    s.style = clamp(s.style, 0, 2);
    s.brightness = clamp(s.brightness, 0, 100);
    s.offAfter = clamp(s.offAfter, 0, kSaverOffCount - 1);
  }
  if (data.extValid) {
    // Masque sur 64 bits (bits 32-63 absents des sauvegardes d'avant 26 intégrées).
    uint64_t mask = data.extensions;
    int old = data.extLayout > 0 ? data.extLayout : 6;
    if (old >= 26) mask |= (uint64_t)data.extensionsHigh << 32;
    if (old < Shell::kBuiltinExtensions) {
      // Nouvelles extensions intégrées (jeux) : activées, plugins décalés.
      uint64_t low = mask & ((1ull << old) - 1);
      uint64_t plugins = (mask >> old) & ((1ull << Package::kMaxPlugins) - 1);
      uint64_t added = ((1ull << Shell::kBuiltinExtensions) - 1) & ~((1ull << old) - 1);
      mask = low | added | (plugins << Shell::kBuiltinExtensions);
    }
    shell.extensionMask() = mask;
    shell.countdownSettings().targetLow = data.countdownLow;
    shell.countdownSettings().targetHigh = data.countdownHigh;
    shell.countdownSettings().label = data.countdownLabel;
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

  // Sans horloge temps réel : dernière heure connue, plus le temps écoulé
  // depuis selon le compteur du système (s'il n'a pas été remis à zéro par
  // un redémarrage, auquel cas il est plus petit qu'à la sauvegarde).
  int64_t saved = (int64_t)(((uint64_t)data.timeHigh << 32) | data.timeLow);
  uint32_t nowMillis = platform::millis();
  bool caughtUp = data.bootMillis != 0 && nowMillis >= data.bootMillis;
  if (caughtUp) saved += nowMillis - data.bootMillis;

  m_power = data.power;
  if (m_power.pending) {
    m_power.pending = 0;
    m_power.interrupted++;
    if (nowMillis < data.bootMillis) m_power.rebooted++;
  }
  Clock& clock = shell.clock();
  if (!clock.hasWallClock()) {
    if (saved > clock.epochMs()) clock.setEpochMs(saved);
    // Fiable seulement si l'heure l'était et que le compteur a continué.
    clock.setStale(data.timeStale != 0 || !caughtUp);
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
  if (memcmp(saved.magic, "LWG1", 4) != 0 || saved.version != 1) return;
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
  if (memcmp(saved.magic, "LWH1", 4) != 0 || saved.version < 1 || saved.version > 4 || !saved.valid) return;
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
  m_sinceTimeSaveMs = 0;
  return true;
}

void Persistence::update(Shell& shell, uint32_t dtMs) {
  if (m_status != Status::Active) return;
  m_sinceCheckMs += (float)dtMs;
  m_sinceTimeSaveMs += (float)dtMs;
  if (m_sinceCheckMs < kCheckPeriodMs) return;
  m_sinceCheckMs = 0;
  // L'heure n'est réécrite chaque minute que si l'Horloge est activée.
  save(shell, shell.clockEnabled() && m_sinceTimeSaveMs >= kTimeSavePeriodMs);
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
