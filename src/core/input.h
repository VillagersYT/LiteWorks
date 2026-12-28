#pragma once

#include <stdint.h>

#include "core/keys.h"

namespace lw {

// Transforme l'état brut du clavier en appuis, avec répétition auto des flèches.
class Input {
 public:
  void update(uint64_t state, uint32_t nowMs);

  bool down(Key k) const { return m_state & keyBit(k); }
  bool pressed(Key k) const { return m_pressed & keyBit(k); }
  bool confirm() const { return pressed(Key::OK) || pressed(Key::Exe); }
  bool any() const { return m_pressed != 0; }

 private:
  static constexpr uint32_t kRepeatDelayMs = 320;
  static constexpr uint32_t kRepeatPeriodMs = 70;

  uint64_t m_state = 0;
  uint64_t m_pressed = 0;
  uint32_t m_repeatAt = 0;
  int m_repeatKey = -1;
};

}  // namespace lw
