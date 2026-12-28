#pragma once

#include <stdint.h>

namespace lw {

// Rendu des glyphes. Les trois premiers styles s'appliquent à tout le texte,
// Segments (afficheur 7 segments) aux chiffres, les lettres passant en Lisse.
enum class FontStyle : uint8_t { Pixel = 0, Smooth = 1, Dots = 2, Segments = 3 };

}  // namespace lw

namespace lw::font {

// Police bitmap 5x8 (colonnes, bit 0 = ligne du haut), avec accents français.
constexpr int kGlyphWidth = 5;
constexpr int kGlyphHeight = 8;
constexpr int kAdvance = 6;

const uint8_t* glyph(uint32_t codepoint);

// Lit un point de code UTF-8 et avance le pointeur.
uint32_t decodeUtf8(const char*& s);

}  // namespace lw::font
