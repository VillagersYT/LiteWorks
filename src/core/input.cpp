#include "core/input.h"

namespace lw {

static constexpr uint64_t kRepeatable =
    keyBit(Key::Left) | keyBit(Key::Up) | keyBit(Key::Down) | keyBit(Key::Right) | keyBit(Key::Backspace);

void Input::update(uint64_t state, uint32_t nowMs) {
  uint64_t edges = state & ~m_state;
  m_pressed = edges;

  uint64_t repeatEdges = edges & kRepeatable;
  if (repeatEdges) {
    m_repeatKey = __builtin_ctzll(repeatEdges);
    m_repeatAt = nowMs + kRepeatDelayMs;
  } else if (m_repeatKey >= 0) {
    uint64_t bit = (uint64_t)1 << m_repeatKey;
    if (!(state & bit)) {
      m_repeatKey = -1;
    } else if ((int32_t)(nowMs - m_repeatAt) >= 0) {
      m_pressed |= bit;
      m_repeatAt = nowMs + kRepeatPeriodMs;
    }
  }

  m_state = state;
}

}  // namespace lw
