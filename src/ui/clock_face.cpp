#include "ui/clock_face.h"

#include "core/font.h"
#include "ui/backdrop.h"

namespace lw {

static const FontStyle kFontStyles[] = {FontStyle::Segments, FontStyle::Smooth, FontStyle::Dots, FontStyle::Pixel};
static const int kScales[] = {3, 4, 6, 8};

void ClockFace::reset(const DateTime& now, const ClockSettings& settings) {
  m_settings = &settings;
  m_now = now;
  m_lastSecond = -1;
  m_time = 0;
  int n = buildMain(m_shown);
  for (int i = 0; i < kMaxChars; i++) {
    m_previous[i] = i < n ? m_shown[i] : 0;
    m_changedAt[i] = -1e6f;
  }
}

int ClockFace::buildMain(char* out) const {
  int n = formatHourMinute(out, m_now, *m_settings);
  if (m_settings->seconds == 2) {
    out[n++] = ':';
    out[n++] = (char)('0' + m_now.second / 10);
    out[n++] = (char)('0' + m_now.second % 10);
    out[n] = 0;
  }
  return n;
}

bool ClockFace::update(const DateTime& now, uint32_t dtMs) {
  m_time += (float)dtMs;
  m_now = now;
  bool redraw = false;

  // Chiffres qui changent : départ de leur animation.
  char current[kMaxChars];
  int n = clamp(buildMain(current), 0, kMaxChars - 1);
  bool sameLayout = true;
  for (int i = 0; i <= n; i++) sameLayout = sameLayout && ((current[i] == ':') == (m_shown[i] == ':'));
  for (int i = 0; i < n; i++) {
    if (current[i] == m_shown[i]) continue;
    m_previous[i] = sameLayout ? m_shown[i] : current[i];
    m_changedAt[i] = sameLayout ? m_time : -1e6f;
    m_shown[i] = current[i];
    redraw = true;
  }
  m_shown[n] = 0;
  for (int i = 0; i < n; i++) {
    if (m_time - m_changedAt[i] < kDigitAnimMs + 20.0f) redraw = true;
  }

  if (m_now.second != m_lastSecond) {
    m_lastSecond = m_now.second;
    redraw = true;
  }
  const ClockSettings& s = *m_settings;
  if (s.style == 0 && s.blink && (m_now.millis < 100 || (m_now.millis >= 500 && m_now.millis < 600))) redraw = true;
  if (s.style == 1 && s.secondHand == 0) redraw = true;
  return redraw;
}

Color ClockFace::clockColor(const Palette& p) const {
  switch (m_settings->color) {
    case 1: return p.text;
    case 2: return toColor(m_settings->customColor);
    default: return p.accent;
  }
}

void ClockFace::drawGlyph(Canvas& c, uint32_t ch, int x, int y, int scale, Color color, uint8_t a) const {
  if (m_settings->glow) {
    int o = max(1, scale * 2 / 3);
    uint8_t ga = (uint8_t)(a * 0.18f);
    c.drawChar(ch, x - o, y, scale, color, ga);
    c.drawChar(ch, x + o, y, scale, color, ga);
    c.drawChar(ch, x, y - o, scale, color, ga);
    c.drawChar(ch, x, y + o, scale, color, ga);
  }
  if (c.textShadow()) {
    int o = max(1, scale / 2);
    c.drawChar(ch, x + o, y + o, scale, 0x0000, (uint8_t)(a * 0.5f));
  }
  c.drawChar(ch, x, y, scale, color, a);
}

void ClockFace::drawDigital(Canvas& c, const Palette& p, const Rect& region, bool preview) const {
  const ClockSettings& s = *m_settings;
  int n = (int)__builtin_strlen(m_shown);
  int scale = kScales[clamp(s.size, 0, 3)];
  bool smallSeconds = s.seconds == 1;
  bool ampm = s.format12 != 0;
  char date[40] = "";
  if (s.date) formatDate(date, sizeof(date), m_now, s.date);

  auto mainWidth = [&](int sc) { return n * font::kAdvance * sc - sc; };
  auto sideWidth = [&](int sc) {
    int side = max(1, sc / 2);
    return (smallSeconds || ampm) ? sc + 2 * font::kAdvance * side : 0;
  };
  int dateScale = 1;
  auto blockHeight = [&](int sc) {
    dateScale = sc >= 5 && region.h > 150 ? 2 : 1;
    return 7 * sc + (date[0] ? 10 + 8 * dateScale : 0);
  };
  while (scale > 2 && (mainWidth(scale) + sideWidth(scale) > region.w - 36 || blockHeight(scale) > region.h - 28)) {
    scale--;
  }
  int height = blockHeight(scale);
  int width = max(mainWidth(scale) + sideWidth(scale), Canvas::textWidth(date, dateScale));
  int cx = region.x + region.w / 2;
  int y = region.y + (region.h - height) / 2;
  if (!preview && s.position == 1) y = region.y + 34;
  if (!preview && s.position == 2) y = region.y + region.h - height - 34;
  int x = cx - width / 2;
  int digitsX = cx - (mainWidth(scale) + sideWidth(scale)) / 2;

  if (s.panel == 1) {
    int pad = max(12, scale * 2);
    drawGlass(c, p, (float)(x - pad), (float)(y - pad), (float)(width + 2 * pad), (float)(height + 2 * pad));
  }

  Color color = clockColor(p);
  c.setFont(kFontStyles[clamp(s.font, 0, 3)]);
  c.setSegmentGhost(s.ghost ? 26 : 0);
  int advance = font::kAdvance * scale;

  // Deux-points : fondu marche / arrêt d'une demi-seconde.
  float ms = (float)m_now.millis;
  float colon = !s.blink ? 1.0f
                         : (ms < 500.0f ? lerp(0.2f, 1.0f, saturate(ms / 90.0f))
                                        : lerp(1.0f, 0.2f, saturate((ms - 500.0f) / 90.0f)));

  Rect saved = c.clip();
  for (int i = 0; i < n; i++) {
    int gx = digitsX + i * advance;
    char ch = m_shown[i];
    if (ch == ':') {
      drawGlyph(c, ':', gx, y, scale, color, alpha(colon));
      continue;
    }
    float progress = (m_time - m_changedAt[i]) / kDigitAnimMs;
    if (s.animation == 0 || progress >= 1.0f || m_previous[i] == ch) {
      drawGlyph(c, (uint8_t)ch, gx, y, scale, color, 255);
      continue;
    }
    float e = easeOutCubic(progress);
    if (s.animation == 1) {
      // Glissement vertical dans la case du chiffre.
      c.setClip(Rect{gx - scale * 2, y - scale, advance + scale * 3, 9 * scale}.intersected(saved));
      int travel = 8 * scale;
      drawGlyph(c, (uint8_t)m_previous[i], gx, y - (int)(e * travel), scale, color, alpha(1.0f - e));
      drawGlyph(c, (uint8_t)ch, gx, y + (int)((1.0f - e) * travel), scale, color, alpha(e));
      c.setClip(saved);
    } else {
      drawGlyph(c, (uint8_t)m_previous[i], gx, y, scale, color, alpha(1.0f - e));
      drawGlyph(c, (uint8_t)ch, gx, y, scale, color, alpha(e));
    }
  }

  // Secondes en petit et AM/PM, à droite des chiffres.
  int side = max(1, scale / 2);
  int sideX = digitsX + mainWidth(scale) + scale;
  if (smallSeconds) {
    char sec[3] = {(char)('0' + m_now.second / 10), (char)('0' + m_now.second % 10), 0};
    c.drawText(sec, sideX, y + 7 * scale - 7 * side, side, color, 210);
  }
  if (ampm) c.drawText(m_now.hour < 12 ? "AM" : "PM", sideX, y, side, color, 210);

  c.setSegmentGhost(0);
  if (date[0]) {
    if (c.font() == FontStyle::Segments) c.setFont(FontStyle::Smooth);
    c.drawTextCentered(date, cx, y + 7 * scale + 10, dateScale, p.text, 220);
  }
  c.setFont(p.font);
}

void ClockFace::drawAnalog(Canvas& c, const Palette& p, const Rect& region) const {
  const ClockSettings& s = *m_settings;
  float cx = region.x + region.w * 0.5f, cy = region.y + region.h * 0.5f;
  float R = min(region.w, region.h) * 0.5f - 14.0f;
  if (R < 20) return;
  if (s.panel == 1) drawGlass(c, p, cx - R - 8, cy - R - 8, 2 * R + 16, 2 * R + 16, R + 8);
  c.strokeCircle(cx, cy, R, 1.5f, p.text, 110);

  Color color = clockColor(p);
  for (int i = 0; i < 60 && s.ticks != 2; i++) {
    bool hour = i % 5 == 0;
    if (!hour && s.ticks != 0) continue;
    float a = (float)i * (kPi / 30.0f), sx = fsin(a), sy = -fcos(a);
    float r0 = hour ? R * 0.84f : R * 0.9f, r1 = R * 0.95f;
    c.fillCapsule(cx + sx * r0, cy + sy * r0, cx + sx * r1, cy + sy * r1, hour ? max(R * 0.018f, 1.2f) : 0.6f,
                  hour ? p.text : p.textDim, hour ? 255 : 170);
  }
  if (s.numerals) {
    int scale = R > 70 ? 2 : 1;
    if (c.font() == FontStyle::Pixel && scale > 1) c.setFont(FontStyle::Smooth);
    static const char* const kNumerals[4] = {"12", "3", "6", "9"};
    for (int i = 0; i < 4; i++) {
      float a = (float)i * (kPi / 2.0f);
      int tx = (int)(cx + fsin(a) * R * 0.68f), ty = (int)(cy - fcos(a) * R * 0.68f);
      c.drawTextCentered(kNumerals[i], tx, ty - 4 * scale, scale, p.text);
    }
    c.setFont(p.font);
  }
  if (s.date) {
    char shortDate[16];
    const char* day = weekdayName(m_now.weekday);
    int k = 0;
    for (; k < 3 && day[k]; k++) shortDate[k] = day[k];
    shortDate[k++] = '.';
    shortDate[k++] = ' ';
    if (m_now.day >= 10) shortDate[k++] = (char)('0' + m_now.day / 10);
    shortDate[k++] = (char)('0' + m_now.day % 10);
    shortDate[k] = 0;
    c.drawTextCentered(shortDate, (int)cx, (int)(cy + R * 0.38f), 1, p.textDim);
  }

  float sec = (float)m_now.second + (s.secondHand == 0 ? (float)m_now.millis / 1000.0f : 0.0f);
  float minute = (float)m_now.minute + sec / 60.0f;
  float hour = (float)(m_now.hour % 12) + minute / 60.0f;
  auto hand = [&](float turns, float back, float length, float width, Color col) {
    float a = turns * 2.0f * kPi, sx = fsin(a), sy = -fcos(a);
    if (c.textShadow()) {
      c.fillCapsule(cx - sx * back + 2, cy - sy * back + 2, cx + sx * length + 2, cy + sy * length + 2, width, 0x0000, 90);
    }
    c.fillCapsule(cx - sx * back, cy - sy * back, cx + sx * length, cy + sy * length, width, col);
  };
  hand(hour / 12.0f, R * 0.08f, R * 0.5f, max(R * 0.045f, 2.0f), p.text);
  hand(minute / 60.0f, R * 0.08f, R * 0.78f, max(R * 0.03f, 1.5f), p.text);
  if (s.secondHand != 2) hand(sec / 60.0f, R * 0.18f, R * 0.88f, 1.0f, color);
  c.fillCircle(cx, cy, max(R * 0.05f, 2.5f), color);
}

// Nombres en toutes lettres (1..59), « une » au féminin pour les heures.
static void numberWords(char*& p, int n, bool feminine) {
  static const char* const kUnits[20] = {"zéro",  "un",       "deux",     "trois",    "quatre", "cinq",    "six",
                                         "sept",  "huit",     "neuf",     "dix",      "onze",   "douze",   "treize",
                                         "quatorze", "quinze", "seize",   "dix-sept", "dix-huit", "dix-neuf"};
  static const char* const kTens[6] = {"", "", "vingt", "trente", "quarante", "cinquante"};
  auto put = [&p](const char* s) {
    while (*s) *p++ = *s++;
  };
  if (n < 20) {
    put(n == 1 && feminine ? "une" : kUnits[n]);
    return;
  }
  put(kTens[n / 10]);
  int u = n % 10;
  if (u == 1) {
    put(feminine ? " et une" : " et un");
  } else if (u > 0) {
    put("-");
    put(kUnits[u]);
  }
}

void ClockFace::drawWords(Canvas& c, const Palette& p, const Rect& region, bool preview) const {
  const ClockSettings& s = *m_settings;
  char hourLine[40], minuteLine[40];
  char* h = hourLine;
  int hour = s.format12 ? m_now.hour % 12 : m_now.hour;
  auto put = [](char*& q, const char* str) {
    while (*str) *q++ = *str++;
  };
  if (m_now.hour == 0) {
    put(h, "minuit");
  } else if (m_now.hour == 12) {
    put(h, "midi");
  } else {
    numberWords(h, hour, true);
    put(h, hour == 1 ? " heure" : " heures");
  }
  *h = 0;
  char* m = minuteLine;
  if (m_now.minute == 0) put(m, "pile");
  else if (m_now.minute == 15) put(m, "et quart");
  else if (m_now.minute == 30) put(m, "et demie");
  else numberWords(m, m_now.minute, false);
  *m = 0;

  const char* lines[3] = {"Il est", hourLine, minuteLine};
  int longest = 0;
  for (const char* line : lines) longest = max(longest, Canvas::textWidth(line, 1));
  int scale = kScales[clamp(s.size, 0, 3)] / 2 + 1;
  while (scale > 1 && (longest * scale > region.w - 40 || 3 * 12 * scale > region.h - 20)) scale--;
  int lineHeight = 11 * scale;
  int height = 3 * lineHeight - 3 * scale;
  int y = region.y + (region.h - height) / 2;
  if (!preview && s.position == 1) y = region.y + 34;
  if (!preview && s.position == 2) y = region.y + region.h - height - 34;
  int cx = region.x + region.w / 2;
  if (s.panel == 1) {
    int w = longest * scale + 32;
    drawGlass(c, p, (float)(cx - w / 2), (float)(y - 14), (float)w, (float)(height + 28));
  }
  c.setFont(kFontStyles[clamp(s.font, 0, 3)] == FontStyle::Segments ? FontStyle::Smooth
                                                                     : kFontStyles[clamp(s.font, 0, 3)]);
  Color color = clockColor(p);
  c.drawTextCentered(lines[0], cx, y, scale, p.textDim);
  c.drawTextCentered(lines[1], cx, y + lineHeight, scale, color);
  c.drawTextCentered(lines[2], cx, y + 2 * lineHeight, scale, color);
  c.setFont(p.font);
}

void ClockFace::draw(Canvas& c, const Palette& p, const Rect& region, bool preview) const {
  switch (m_settings->style) {
    case 1: drawAnalog(c, p, region); break;
    case 2: drawWords(c, p, region, preview); break;
    default: drawDigital(c, p, region, preview); break;
  }
}

}  // namespace lw
