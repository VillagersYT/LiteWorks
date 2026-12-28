#pragma once

#include <stdint.h>

namespace lw {

// Pourcentage de batterie stable à partir d'une tension bruitée.
// - Mesure chaque seconde ; médiane des 7 dernières (élimine les creux
//   passagers dus à la consommation), puis lissage.
// - Courbe de décharge Li-ion (la tension n'est pas linéaire).
// - Sur batterie : le pourcentage ne fait que baisser (doucement).
// - En charge, la tension du chargeur gonfle la mesure : on part du dernier
//   pourcentage connu et on monte d'au plus 1 % toutes les 45 s, guidé par la
//   tension corrigée. Branchée mais charge terminée : vers 100 %.
class BatteryMonitor {
 public:
  void update(uint32_t dtMs);
  int percent() const { return m_shown; }  // -1 si inconnu
  bool charging() const { return m_charging; }
  bool plugged() const { return m_plugged; }
  // Vrai si l'affichage a changé depuis le dernier appel.
  bool takeChanged() {
    bool c = m_changed;
    m_changed = false;
    return c;
  }

 private:
  static constexpr int kSamples = 7;

  void sample();

  float m_samples[kSamples] = {};
  int m_count = 0, m_next = 0;
  float m_filtered = 0;
  int m_shown = -1;
  bool m_charging = false, m_plugged = false;
  bool m_changed = false;
  uint32_t m_sinceSample = 1000;  // première mesure tout de suite
  uint32_t m_sinceStep = 0;       // depuis le dernier changement d'affichage
  uint32_t m_highFor = 0;         // durée d'une mesure nettement plus haute (sur batterie)
};

// Pourcentage d'après la tension au repos d'une cellule Li-ion.
int batteryPercentFromVoltage(float volts);

}  // namespace lw
