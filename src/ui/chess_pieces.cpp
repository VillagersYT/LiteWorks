#include "ui/chess_pieces.h"

namespace lw {

namespace {

// Formes sur une grille de 32 unités centrée (y vers le bas, socle vers +13).
enum Kind : uint8_t { kRect, kCircle, kCapsule, kDetailCapsule, kDetailCircle, kEnd };
struct Shape {
  Kind kind;
  float a, b, c, d, e;  // rect : x y w h r · cercle : x y r · capsule : ax ay bx by r
};

const Shape kPawn[] = {
    {kRect, -9, 9, 18, 5, 2},       {kRect, -7, 5, 14, 5.5f, 2.5f}, {kCapsule, 0, 0, 0, 6, 3.6f},
    {kRect, -5.5f, -1.5f, 11, 3, 1.5f}, {kCircle, 0, -6.5f, 5, 0, 0}, {kEnd, 0, 0, 0, 0, 0},
};
const Shape kKnightShape[] = {
    {kRect, -9.5f, 9, 19, 5, 2},     {kCapsule, 1, 8, 2.5f, -5, 6.5f}, {kCapsule, 6, -5, 7.5f, 7, 3.6f},
    {kCapsule, 2, -7, -8.5f, -1, 4.4f}, {kCapsule, 3, -10, 4.5f, -14, 1.9f}, {kRect, -6, 5, 13, 5, 2},
    {kDetailCircle, -1.5f, -6.5f, 1.1f, 0, 0}, {kDetailCircle, -9.5f, -1.5f, 0.8f, 0, 0},
    {kDetailCapsule, 6.5f, -4, 7.5f, 4, 0.6f}, {kEnd, 0, 0, 0, 0, 0},
};
const Shape kBishop[] = {
    {kRect, -9, 9, 18, 5, 2},       {kRect, -6, 6, 12, 4, 2},     {kCapsule, 0, -2, 0, 3, 5.4f},
    {kRect, -5.5f, 3.5f, 11, 3, 1.5f}, {kCircle, 0, -6, 5.2f, 0, 0}, {kCircle, 0, -13, 2.1f, 0, 0},
    {kDetailCapsule, -2, -8, 2.2f, -4, 0.75f}, {kEnd, 0, 0, 0, 0, 0},
};
const Shape kRookShape[] = {
    {kRect, -10, 9, 20, 5, 2},        {kRect, -8, 5.5f, 16, 4.5f, 1.5f}, {kRect, -6, -4, 12, 11, 1},
    {kRect, -8.5f, -8, 17, 5, 1.2f},  {kRect, -8.5f, -12, 4.6f, 5, 1},   {kRect, -2.3f, -12, 4.6f, 5, 1},
    {kRect, 3.9f, -12, 4.6f, 5, 1},   {kDetailCapsule, -5, -3.2f, 5, -3.2f, 0.5f}, {kEnd, 0, 0, 0, 0, 0},
};
const Shape kQueen[] = {
    {kRect, -10, 9, 20, 5, 2},      {kRect, -7.5f, 5, 15, 5, 2},   {kCapsule, 0, -3, 0, 4, 4.8f},
    {kCapsule, -8, -9, -4, -4, 1.2f}, {kCapsule, 8, -9, 4, -4, 1.2f}, {kCapsule, -4, -11, -2, -4, 1.2f},
    {kCapsule, 4, -11, 2, -4, 1.2f}, {kCapsule, 0, -12, 0, -4, 1.2f}, {kRect, -7.5f, -6, 15, 3.5f, 1.7f},
    {kCircle, -8, -9.5f, 1.9f, 0, 0}, {kCircle, 8, -9.5f, 1.9f, 0, 0}, {kCircle, -4, -11.5f, 1.9f, 0, 0},
    {kCircle, 4, -11.5f, 1.9f, 0, 0}, {kCircle, 0, -12.5f, 2, 0, 0},   {kEnd, 0, 0, 0, 0, 0},
};
const Shape kKingShape[] = {
    {kRect, -10, 9, 20, 5, 2},      {kRect, -7.5f, 5, 15, 5, 2},  {kCapsule, 0, -2, 0, 4, 5.2f},
    {kCircle, 0, -6.5f, 4.6f, 0, 0}, {kRect, -7, -5, 14, 3.5f, 1.7f}, {kCapsule, 0, -15, 0, -9.5f, 1.4f},
    {kCapsule, -3, -13, 3, -13, 1.4f}, {kEnd, 0, 0, 0, 0, 0},
};

const Shape* shapes(int type) {
  switch (type) {
    case 1: return kPawn;
    case 2: return kKnightShape;
    case 3: return kBishop;
    case 4: return kRookShape;
    case 5: return kQueen;
    default: return kKingShape;
  }
}

}  // namespace

void drawChessPiece(Canvas& c, int type, int color, float cx, float cy, float size, uint8_t alpha, int style) {
  if (type < 1 || type > 6) return;
  if (!c.intersects((int)(cx - size * 0.6f), (int)(cy - size * 0.6f), (int)(size * 1.2f) + 2, (int)(size * 1.2f) + 2)) {
    return;
  }
  const Color fill = color == 0 ? toColor(0xF6F2E8) : toColor(0x34353C);
  const Color line = color == 0 ? toColor(0x1C1C20) : toColor(0x08080A);
  const Color detail = color == 0 ? toColor(0x1C1C20) : toColor(0xA0A0A8);

  if (style == 1) {
    // Jeton rond avec l'initiale française.
    static const char* const kLetters[7] = {"", "P", "C", "F", "T", "D", "R"};
    float r = size * 0.4f;
    c.fillCircle(cx, cy, r + 1.2f, line, alpha);
    c.fillCircle(cx, cy, r, fill, alpha);
    c.strokeCircle(cx, cy, r * 0.78f, 1.0f, detail, (uint8_t)(alpha / 2));
    int scale = size >= 20 ? 2 : 1;
    c.drawTextCentered(kLetters[type], (int)(cx + 0.5f), (int)(cy - 4.0f * scale + 0.5f), scale, detail, alpha);
    return;
  }

  float k = size / 32.0f;
  float o = max(0.9f, size * 0.05f);
  const Shape* list = shapes(type);
  for (int pass = 0; pass < 3; pass++) {
    Color col = pass == 0 ? line : (pass == 1 ? fill : detail);
    float grow = pass == 0 ? o : 0.0f;
    for (const Shape* s = list; s->kind != kEnd; s++) {
      bool isDetail = s->kind == kDetailCapsule || s->kind == kDetailCircle;
      if (isDetail != (pass == 2)) continue;
      switch (s->kind) {
        case kRect:
          c.fillRoundRect(cx + s->a * k - grow, cy + s->b * k - grow, s->c * k + 2 * grow, s->d * k + 2 * grow,
                          s->e * k + grow, col, alpha);
          break;
        case kCircle:
        case kDetailCircle:
          c.fillCircle(cx + s->a * k, cy + s->b * k, s->c * k + grow, col, alpha);
          break;
        case kCapsule:
        case kDetailCapsule:
          c.fillCapsule(cx + s->a * k, cy + s->b * k, cx + s->c * k, cy + s->d * k, max(0.5f, s->e * k) + grow, col,
                        alpha);
          break;
        default:
          break;
      }
    }
  }
}

}  // namespace lw
