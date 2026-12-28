#pragma once

#include <stdint.h>

namespace lw {

// Chronomètre et minuteur, gérés par le Shell : ils continuent de tourner
// quand on quitte leur app. Temps réel (compteur du système en ms).
// Note : une vraie extinction (ON/OFF) arrête ce compteur, donc les met en
// pause de fait.
class Stopwatch {
 public:
  static constexpr int kMaxLaps = 8;

  bool running() const { return m_running; }
  uint32_t elapsed(uint32_t now) const { return m_accumulated + (m_running ? now - m_start : 0); }
  void toggle(uint32_t now);
  void lap(uint32_t now);
  void reset();
  int lapCount() const { return m_lapCount; }
  uint32_t lapTime(int i) const { return m_laps[i]; }  // temps total au tour i

 private:
  bool m_running = false;
  uint32_t m_start = 0, m_accumulated = 0;
  uint32_t m_laps[kMaxLaps] = {};
  int m_lapCount = 0;
};

class CountdownTimer {
 public:
  enum class State : uint8_t { Idle, Running, Paused, Ringing };

  State state() const { return m_state; }
  uint32_t duration() const { return m_duration; }
  uint32_t remaining(uint32_t now) const;
  void start(uint32_t now, uint32_t durationMs);
  void togglePause(uint32_t now);
  void reset() { m_state = State::Idle; }
  void stopRinging() { m_state = State::Idle; }
  // true au moment où le temps est écoulé.
  bool update(uint32_t now);

 private:
  State m_state = State::Idle;
  uint32_t m_duration = 5 * 60 * 1000;
  uint32_t m_end = 0, m_left = 0;
};

// Réglages du compte à rebours (sauvegardés).
struct CountdownSettings {
  uint32_t targetLow = 0, targetHigh = 0;  // date visée, ms depuis 1970 (0 : aucune)
  int32_t label = 0;
};

}  // namespace lw
