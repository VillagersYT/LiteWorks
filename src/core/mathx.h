#pragma once

// Maths autonomes : aucune dépendance à libm, pour garder l'app externe légère.

namespace lw {

constexpr float kPi = 3.14159265f;

template <class T> constexpr T min(T a, T b) { return a < b ? a : b; }
template <class T> constexpr T max(T a, T b) { return a > b ? a : b; }
template <class T> constexpr T clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

inline float absf(float x) { return x < 0 ? -x : x; }
// Écrit sans clamp() : la forme générique fait planter GCC ARM 14.2 (-Os + LTO).
inline float saturate(float t) {
  if (t > 0.0f) return t < 1.0f ? t : 1.0f;
  return 0.0f;
}
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float fsqrt(float x) { return __builtin_sqrtf(x); }

inline int ifloor(float x) {
  int i = (int)x;
  return (x < (float)i) ? i - 1 : i;
}

inline int iceil(float x) {
  int i = (int)x;
  return (x > (float)i) ? i + 1 : i;
}

// Sinus approché (erreur < 0.001), suffisant pour les animations.
inline float fsin(float x) {
  const float twoPi = 2.0f * kPi;
  x -= twoPi * (float)ifloor((x + kPi) / twoPi);
  float y = (4.0f / kPi) * x - (4.0f / (kPi * kPi)) * x * absf(x);
  return 0.225f * (y * absf(y) - y) + y;
}

inline float fcos(float x) { return fsin(x + kPi * 0.5f); }

// Courbes d'accélération, t dans [0, 1].
inline float easeOutCubic(float t) {
  t = 1.0f - saturate(t);
  return 1.0f - t * t * t;
}

inline float easeInOutCubic(float t) {
  t = saturate(t);
  if (t < 0.5f) return 4.0f * t * t * t;
  float u = -2.0f * t + 2.0f;
  return 1.0f - u * u * u * 0.5f;
}

inline float easeOutBack(float t) {
  const float c1 = 1.70158f, c3 = c1 + 1.0f;
  float u = saturate(t) - 1.0f;
  return 1.0f + c3 * u * u * u + c1 * u * u;
}

// Ressort amorti : donne aux déplacements un côté physique, « console ».
struct Spring {
  float value = 0, velocity = 0, target = 0;
  float stiffness = 240.0f, damping = 27.0f;

  void snap(float v) {
    value = target = v;
    velocity = 0;
  }

  bool settled() const { return value == target && velocity == 0; }

  // Renvoie true si la valeur a bougé pendant ce pas.
  bool step(float dtSeconds) {
    if (settled()) return false;
    float remaining = dtSeconds;
    while (remaining > 0) {
      float h = min(remaining, 0.004f);
      float accel = stiffness * (target - value) - damping * velocity;
      velocity += accel * h;
      value += velocity * h;
      remaining -= h;
    }
    if (absf(target - value) < 0.0015f && absf(velocity) < 0.01f) {
      value = target;
      velocity = 0;
    }
    return true;
  }
};

}  // namespace lw
