#pragma once

// Outils partagés par vm.cpp et console_builtins.cpp (usage interne).
#include "script/vm.h"

namespace lw::script {

// Petit tampon de texte (messages d'erreur, str()).
struct Writer {
  char* out;
  int capacity;
  int length;

  void put(char c) {
    if (length < capacity - 1) out[length++] = c;
    out[length] = 0;
  }
  void put(const char* s, int n = -1) {
    for (int i = 0; n < 0 ? s[i] != 0 : i < n; i++) put(s[i]);
  }
  void putInt(int32_t v) {
    char d[12];
    int n = 0;
    uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
    do {
      d[n++] = (char)('0' + u % 10);
      u /= 10;
    } while (u);
    if (v < 0) put('-');
    while (n) put(d[--n]);
  }
  void putUnsigned(uint32_t u, int minDigits) {
    char d[12];
    int n = 0;
    do {
      d[n++] = (char)('0' + u % 10);
      u /= 10;
    } while (u || n < minDigits);
    while (n) put(d[--n]);
  }
  void putFloat(float v);
  bool full() const { return length >= capacity - 1; }
};

inline bool isIntLike(const Value& v) { return v.type == Type::Int || v.type == Type::Bool; }
inline bool isNumber(const Value& v) { return isIntLike(v) || v.type == Type::Float; }
inline bool isString(const Value& v) { return v.type == Type::StrConst || v.type == Type::Str; }
inline float numberOf(const Value& v) { return v.type == Type::Float ? v.f : (float)v.i; }

inline Value makeInt(int32_t i) {
  Value v;
  v.type = Type::Int;
  v.i = i;
  return v;
}
inline Value makeFloat(float f) {
  Value v;
  v.type = Type::Float;
  v.f = f;
  return v;
}
inline Value makeBool(bool b) {
  Value v;
  v.type = Type::Bool;
  v.i = b ? 1 : 0;
  return v;
}
inline Value makeNone() {
  Value v;
  v.type = Type::None;
  v.i = 0;
  return v;
}

// Pow en double précision (console).
double consolePow(double x, double y, bool& ok);

}  // namespace lw::script
