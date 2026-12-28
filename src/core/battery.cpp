#include "core/battery.h"

#include "core/mathx.h"
#include "platform/platform.h"

namespace lw {

// Courbe de décharge typique d'une cellule Li-ion (tension au repos).
static const float kCurve[][2] = {
    {3.45f, 0},  {3.58f, 10}, {3.64f, 20}, {3.68f, 30}, {3.71f, 40},  {3.75f, 50},
    {3.80f, 60}, {3.87f, 70}, {3.95f, 80}, {4.05f, 90}, {4.15f, 100},
};

static constexpr float kChargerOffset = 0.15f;  // surtension due au chargeur
static constexpr uint32_t kSampleMs = 1000;
static constexpr uint32_t kChargeStepMs = 45000;   // +1 % au plus, en charge
static constexpr uint32_t kFullStepMs = 3000;      // vers 100 % une fois chargée
static constexpr uint32_t kDropStepMs = 4000;      // -1 % au plus, sur batterie
static constexpr uint32_t kRecoverMs = 60000;      // hausse durable sur batterie

int batteryPercentFromVoltage(float v) {
  const int n = (int)(sizeof(kCurve) / sizeof(kCurve[0]));
  if (v <= kCurve[0][0]) return 0;
  if (v >= kCurve[n - 1][0]) return 100;
  for (int i = 1; i < n; i++) {
    if (v <= kCurve[i][0]) {
      float t = (v - kCurve[i - 1][0]) / (kCurve[i][0] - kCurve[i - 1][0]);
      return (int)(lerp(kCurve[i - 1][1], kCurve[i][1], t) + 0.5f);
    }
  }
  return 100;
}

void BatteryMonitor::update(uint32_t dtMs) {
  m_sinceSample += dtMs;
  m_sinceStep += dtMs;
  if (m_sinceSample < kSampleMs) return;
  m_sinceSample = 0;
  sample();
}

void BatteryMonitor::sample() {
  float v = platform::batteryVoltage();
  if (v < 0) return;  // pas de mesure sur cette plateforme
  bool charging = platform::batteryCharging();
  bool plugged = platform::usbPlugged() || charging;
  if (charging != m_charging) m_count = 0;  // la correction change : repartir à zéro
  if (charging != m_charging || plugged != m_plugged) m_changed = true;
  m_charging = charging;
  m_plugged = plugged;

  // Médiane des dernières mesures, puis lissage.
  m_samples[m_next] = charging ? v - kChargerOffset : v;
  m_next = (m_next + 1) % kSamples;
  bool first = m_count == 0;
  if (m_count < kSamples) m_count++;
  float sorted[kSamples] = {};
  for (int i = 0; i < m_count; i++) sorted[i] = m_samples[(m_next - 1 - i + kSamples) % kSamples];
  for (int i = 1; i < m_count; i++) {
    for (int j = i; j > 0 && sorted[j] < sorted[j - 1]; j--) {
      float tmp = sorted[j];
      sorted[j] = sorted[j - 1];
      sorted[j - 1] = tmp;
    }
  }
  float median = sorted[m_count / 2];
  m_filtered = first ? median : m_filtered + (median - m_filtered) * 0.2f;
  int target = batteryPercentFromVoltage(m_filtered);

  int shown = m_shown;
  if (shown < 0) {
    if (m_count >= 3) shown = target;  // attend 3 mesures pour démarrer sur une médiane
  } else if (plugged && !charging) {
    // Charge terminée : on rejoint 100 %.
    if (shown < 100 && m_sinceStep >= kFullStepMs) shown++;
  } else if (charging) {
    // En charge : monte doucement, jamais au-delà de la mesure corrigée.
    if (target > shown && shown < 99 && m_sinceStep >= kChargeStepMs) shown++;
  } else {
    // Sur batterie : baisse doucement ; ne remonte qu'après une hausse durable.
    if (target < shown && m_sinceStep >= kDropStepMs) shown--;
    m_highFor = target >= shown + 6 ? m_highFor + kSampleMs : 0;
    if (m_highFor >= kRecoverMs) {
      shown = target;
      m_highFor = 0;
    }
  }
  if (shown != m_shown) {
    m_shown = shown;
    m_sinceStep = 0;
    m_changed = true;
  }
}

}  // namespace lw
