#pragma once

#include <stdint.h>

namespace lw {

struct DateTime {
  int year, month, day;        // month 1..12
  int hour, minute, second;    // 24 h
  int millis;
  int weekday;                 // 0 = dimanche
};

// Préférences d'affichage de l'heure, partagées par l'app Horloge et la
// barre d'état du lanceur.
struct ClockSettings {
  int style = 0;        // 0 numérique, 1 analogique, 2 en lettres
  int font = 0;         // 0 segments, 1 lisse, 2 points, 3 pixel
  int size = 2;         // 0 petite .. 3 géante
  int format12 = 0;     // 0 : 24 h, 1 : 12 h
  int seconds = 1;      // 0 masquées, 1 petites, 2 grandes
  int blink = 1;        // deux-points clignotants
  int animation = 1;    // 0 aucune, 1 glissement, 2 fondu
  int leadingZero = 1;  // 09:05 plutôt que 9:05
  int date = 1;         // 0 masquée, 1 longue, 2 jj/mm/aaaa, 3 aaaa-mm-jj
  int color = 0;        // 0 accent, 1 texte, 2 perso
  uint32_t customColor = 0xFFD166;
  int ghost = 1;        // segments éteints visibles
  int glow = 0;         // lueur autour des chiffres
  int panel = 1;        // 0 aucun, 1 carte en verre, 2 fond noir
  int position = 0;     // 0 centre, 1 haut, 2 bas
  int ticks = 0;        // analogique : 0 heures + minutes, 1 heures, 2 aucune
  int secondHand = 0;   // analogique : 0 fluide, 1 saccadée, 2 masquée
  int numerals = 1;     // analogique : chiffres 12/3/6/9
  int statusBar = 1;    // heure dans la barre d'état du lanceur
};

// « 14:05 », « 2:05 » (12 h sans zéro)... selon les préférences. Renvoie la longueur.
int formatHourMinute(char* out, const DateTime& t, const ClockSettings& s);
// Date selon le style ClockSettings::date (1 longue, 2 jj/mm/aaaa, 3 aaaa-mm-jj).
void formatDate(char* out, int capacity, const DateTime& t, int style);
const char* weekdayName(int weekday);
const char* monthName(int month);

int64_t daysFromCivil(int y, int m, int d);
void civilFromDays(int64_t days, int& y, int& m, int& d);
int daysInMonth(int year, int month);

// Heure locale. L'API des apps externes n'a pas d'horloge temps réel : sur la
// calculatrice, l'heure part de celle de la compilation puis se règle dans
// l'app. Le simulateur suit l'horloge du PC.
class Clock {
 public:
  void init();
  DateTime now() const;
  void set(const DateTime& dt);
  int64_t epochMs() const { return sourceMs() + m_offsetMs; }  // heure locale, ms depuis 1970
  void setEpochMs(int64_t ms) { m_offsetMs = ms - sourceMs(); }

  // Heure peut-être fausse : la calculatrice a été éteinte (son compteur
  // s'arrête alors) ou a redémarré. Réglée par l'utilisateur = vérifiée.
  bool stale() const { return m_stale; }
  void setStale(bool stale) { m_stale = stale; }
  bool hasWallClock() const { return m_wall; }

 private:
  int64_t sourceMs() const;

  int64_t m_offsetMs = 0;
  bool m_wall = false;
  bool m_stale = false;
};

}  // namespace lw
