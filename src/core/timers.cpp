#include "core/timers.h"

namespace lw {

void Stopwatch::toggle(uint32_t now) {
  if (m_running) {
    m_accumulated += now - m_start;
  } else {
    m_start = now;
  }
  m_running = !m_running;
}

void Stopwatch::lap(uint32_t now) {
  if (!m_running) return;
  if (m_lapCount == kMaxLaps) {
    for (int i = 1; i < kMaxLaps; i++) m_laps[i - 1] = m_laps[i];
    m_lapCount--;
  }
  m_laps[m_lapCount++] = elapsed(now);
}

void Stopwatch::reset() {
  m_running = false;
  m_accumulated = 0;
  m_lapCount = 0;
}

uint32_t CountdownTimer::remaining(uint32_t now) const {
  switch (m_state) {
    case State::Running: return (int32_t)(m_end - now) > 0 ? m_end - now : 0;
    case State::Paused: return m_left;
    case State::Ringing: return 0;
    default: return m_duration;
  }
}

void CountdownTimer::start(uint32_t now, uint32_t durationMs) {
  m_duration = durationMs;
  m_end = now + durationMs;
  m_state = durationMs > 0 ? State::Running : State::Idle;
}

void CountdownTimer::togglePause(uint32_t now) {
  if (m_state == State::Running) {
    m_left = remaining(now);
    m_state = State::Paused;
  } else if (m_state == State::Paused) {
    m_end = now + m_left;
    m_state = State::Running;
  }
}

bool CountdownTimer::update(uint32_t now) {
  if (m_state != State::Running || (int32_t)(m_end - now) > 0) return false;
  m_state = State::Ringing;
  return true;
}

}  // namespace lw
