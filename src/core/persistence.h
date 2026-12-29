#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ui/screensaver.h"
#include "core/theme.h"

namespace lw {

class Shell;

// Préférences de Snake, sauvegardées avec le reste.
struct SnakePrefs {
  int best = 0;
  int speed = 1;  // 0 lente, 1 normale, 2 rapide
  int walls = 0;  // 0 solides, 1 traversables
  int grid = 1;   // 0 aucune, 1 damier, 2 points
};

// Réglages de l'interface (Paramètres > Accueil et animations).
struct UiSettings {
  int battery = 0;     // 0 icône + %, 1 icône seule, 2 masquée
  int showName = 1;    // « LiteWorks » dans la barre d'état
  int showCaption = 1; // nom et description de l'app sous les tuiles
  int showDots = 1;    // points de pagination
  int animSpeed = 1;   // 0 rapides, 1 normales, 2 douces
};

// Appels au noyau hors API officielle : essayés une fois sous surveillance.
enum ProbeBits : uint32_t {
  kProbeHomePending = 1u << 0,
  kProbeHomeBad = 1u << 1,
  kProbeBatteryPending = 1u << 2,
  kProbeBatteryBad = 1u << 3,
};

// Journal de la touche ON/OFF en mode « extinction réelle » (diagnostic).
// Temps d'attente au rallumage (écran prêt, en ms) : diagnostic.
struct WakeStats {
  uint32_t count, lastMs, totalMs, maxMs;
};

struct PowerStats {
  uint32_t attempts;     // demandes d'extinction
  uint32_t suspended;    // extinctions réelles, retour dans LiteWorks
  uint32_t noEffect;     // le système n'a pas éteint (repli écran éteint)
  uint32_t interrupted;  // LiteWorks ne s'est pas retrouvé au rallumage
  uint32_t rebooted;     // … dont après un redémarrage complet
  uint32_t pending;      // demande en cours (pour détecter une interruption)
};

// Contenu de liteworks.sav. L'enregistrement a une taille fixe (kRecordSize)
// pour être toujours réécrit sur place.
struct SaveData {
  char magic[4];  // "LWS1"
  uint32_t version;
  uint32_t timeLow, timeHigh;  // ancienne heure connue (conservé pour la taille)
  // À partir d'ici : comparé pour savoir s'il faut réécrire.
  SnakePrefs snake;
  // Anciens réglages d'horloge (19 entiers) : conservés pour que la
  // disposition des sauvegardes existantes reste compatible.
  uint32_t legacyClock[19];
  char themeName[20];
  int32_t themeKind;   // Theme::custom du thème courant
  int32_t themeCount;  // thèmes modifiés ou créés dans l'app
  Theme themes[ThemeManager::kMaxThemes];
  // Ajouts de la v1.1 (zéro dans les anciennes sauvegardes).
  int32_t powerMode;  // 0 extinction réelle (défaut), 1 écran éteint
  PowerStats power;
  int32_t timeStale;  // ancien indicateur d'heure à vérifier (conservé)
  // Non comparé : compteur du système au moment de la sauvegarde (détection
  // d'un redémarrage pendant une extinction).
  uint32_t bootMillis;
  // Ajouts de la v0.5 (zéro dans les anciennes sauvegardes).
  int32_t uiValid;  // 1 si `ui` est renseigné
  UiSettings ui;
  uint32_t hiddenThemes;  // thèmes intégrés (bits 0-7) / fichiers (bits 8-31) supprimés
  uint32_t probes;        // ProbeBits
  // Ajouts de la v0.6 (zéro dans les anciennes sauvegardes).
  int32_t extValid;  // 1 si `extensions` est renseigné
  uint32_t extensions;  // bit n : extension n activée
  // Anciens réglages du compte à rebours (conservés pour la compatibilité).
  uint32_t countdownLow, countdownHigh;
  int32_t countdownLabel;
  // Ajouts de la v0.7 : 8 entiers par plugin script (store_set / store_get).
  int32_t pluginValid;
  int32_t pluginStore[8][8];
  // Ajout de la v0.9 : nombre d'extensions intégrées au moment de la
  // sauvegarde (0 = 6, avant les jeux) : les bits des plugins suivent.
  int32_t extLayout;
  // Ajout de la v1.1 (26 intégrées + 8 plugins > 32) : bits 32-63 du masque
  // des extensions (zéro dans les anciennes sauvegardes).
  uint32_t extensionsHigh;
  // Ajout : premier lancement terminé (0 dans les anciennes sauvegardes :
  // l'assistant s'affiche une fois après la mise à jour).
  int32_t setupDone;
  // Ajout : mesures du rallumage (zéro dans les anciennes sauvegardes).
  WakeStats wake;
  // Ajout : écran de veille (saverValid = 0 dans les anciennes sauvegardes :
  // réglages par défaut).
  int32_t saverValid;
  ScreenSaverSettings saver;
};

// Sauvegarde dans l'espace de fichiers de la calculatrice (fichier
// liteworks.sav). Désactivée tant que le fichier n'existe pas : on l'active
// depuis « À propos », après avoir vérifié le diagnostic.
class Persistence {
 public:
  static constexpr uint32_t kRecordSize = 2048;
  static constexpr uint32_t kGamesRecordSize = 2048;  // lwgames.sav (jeux)
  static constexpr uint32_t kLayoutRecordSize = 1024;  // lwhome.sav (ordre, dossiers)
  enum class Status : uint8_t { Unavailable, Disabled, Active };

  void init(Shell& shell);  // détecte l'espace et charge la sauvegarde
  void update(Shell& shell, uint32_t dtMs);
  void flush(Shell& shell);  // sauvegarde immédiate (sortie, veille)
  // Fichier quelconque de l'espace de fichiers (ex. lwnotes.sav du
  // Bloc-notes), si la sauvegarde est active. read : nullptr si absent.
  // write : taille fixe conseillée (réécriture sur place) ; false si
  // l'espace est plein ou indisponible.
  const uint8_t* readRecord(const char* name, size_t& length) const;
  bool writeRecord(const char* name, const uint8_t* data, size_t length);
  bool enable(Shell& shell);

  // Journal de veille : demande enregistrée (et écrite) avant l'extinction,
  // puis résultat au retour. Une demande restée en cours au lancement
  // suivant = LiteWorks n'a pas été retrouvé au rallumage.
  void noteSleepAttempt(Shell& shell);
  void noteSleepResult(bool suspended);
  const PowerStats& powerStats() const { return m_power; }
  void noteWake(uint32_t ms) {
    m_wake.count++;
    m_wake.lastMs = ms;
    m_wake.totalMs += ms;
    if (ms > m_wake.maxMs) m_wake.maxMs = ms;
  }
  const WakeStats& wakeStats() const { return m_wake; }

  // Essai surveillé d'un appel au noyau : begin() renvoie false s'il a déjà
  // échoué (ou fait planter l'app) ; la demande est écrite avant l'appel.
  bool probeBegin(Shell& shell, uint32_t pendingBit, uint32_t badBit);
  void probeEnd(Shell& shell, uint32_t pendingBit, uint32_t badBit, bool ok);

  Status status() const { return m_status; }
  int model() const { return m_model; }
  uint32_t used() const;
  uint32_t capacity() const { return m_size; }

 private:
  void loadGames(Shell& shell);
  bool saveGames(Shell& shell);
  void loadLayout(Shell& shell);
  bool saveLayout(Shell& shell);
  void snapshot(Shell& shell, SaveData& out) const;
  void apply(Shell& shell, const SaveData& data);
  bool save(Shell& shell, bool force);

  Status m_status = Status::Unavailable;
  int m_model = 0;
  uint8_t* m_base = nullptr;
  uint32_t m_size = 0;
  float m_sinceCheckMs = 0;
  PowerStats m_power{};
  WakeStats m_wake{};
  uint32_t m_probes = 0;
};

}  // namespace lw
