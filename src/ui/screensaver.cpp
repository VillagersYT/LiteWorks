#include "ui/screensaver.h"

#include "platform/platform.h"
#include "ui/first_run.h"

namespace lw {

const char* const kSaverDelayNames[kSaverDelayCount] = {"Désactivé", "30 s", "1 min", "2 min", "5 min", "10 min"};
const char* const kSaverOffNames[kSaverOffCount] = {"Jamais", "5 min", "15 min", "30 min"};
// Horloge en dernier : masquée dans Paramètres tant que l'app Horloge est désactivée.
const char* const kSaverStyleNames[3] = {"Logo", "Bulles", "Horloge"};

uint32_t saverDelayMs(int index) {
  static const uint32_t kMs[kSaverDelayCount] = {0, 30000, 60000, 120000, 300000, 600000};
  return kMs[clamp(index, 0, kSaverDelayCount - 1)];
}

uint32_t saverOffMs(int index) {
  static const uint32_t kMs[kSaverOffCount] = {0, 300000, 900000, 1800000};
  return kMs[clamp(index, 0, kSaverOffCount - 1)];
}

namespace {
constexpr float kFadeMs = 900.0f;   // baisse de la lumière
constexpr float kFrameMs = 66.0f;   // ~15 images/s : animation lente, économe
constexpr float kLogo = 52.0f;      // côté du logo
constexpr float kLogoGap = 7.0f;    // entre le logo et le nom
}  // namespace

float ScreenSaver::rand01() {
  m_seed = m_seed * 1664525u + 1013904223u;
  return (float)((m_seed >> 8) & 0xFFFF) / 65535.0f;
}

void ScreenSaver::setLight(uint8_t level) {
  if (level == m_level) return;
  m_level = level;
  platform::setBacklight(level);
}

void ScreenSaver::start(uint8_t backlight, uint32_t seed) {
  m_active = true;
  m_dark = false;
  m_saved = backlight ? backlight : 255;
  m_level = m_saved;
  m_ms = 0;
  m_frameMs = 0;
  m_seed = seed | 1;
  m_w = m_h = 0;  // position tirée à la 1re image (taille du bloc connue)
  m_x = rand01();
  m_y = rand01();
  m_vx = rand01() < 0.5f ? -0.018f : 0.018f;  // px par ms
  m_vy = rand01() < 0.5f ? -0.012f : 0.012f;
  m_hue = rand01() * 360.0f;
  for (Bubble& b : m_bubbles) {
    b.r = 6 + rand01() * 22;
    b.x = rand01() * kScreenWidth;
    b.y = rand01() * (kScreenHeight + 60);
    b.speed = 0.008f + rand01() * 0.018f;
    b.phase = rand01() * 6.28f;
  }
}

void ScreenSaver::stop() {
  if (!m_active) return;
  m_active = false;
  m_level = 0;  // force le réglage
  setLight(m_saved);
}

void ScreenSaver::blockSize(const ScreenSaverSettings& s, bool showTime, const DateTime& now,
                            const ClockSettings& clock, float& w, float& h) {
  if (s.style == 0 || (s.style == 2 && !showTime) || (s.style == 1 && !showTime)) {
    w = max(kLogo, (float)Canvas::textWidth("LiteWorks", 2));
    h = kLogo + kLogoGap + 7.0f * 2;
    return;
  }
  char hm[12], date[40];
  formatHourMinute(hm, now, clock);
  formatDate(date, sizeof(date), now, 1);
  int scale = s.style == 1 ? 3 : 5;
  w = (float)max(Canvas::textWidth(hm, scale), Canvas::textWidth(date, 1));
  h = 7.0f * scale + 6.0f + 8.0f;
}

bool ScreenSaver::update(uint32_t dtMs, const ScreenSaverSettings& s, bool showTime, const DateTime& now,
                         const ClockSettings& clock) {
  if (!m_active) return false;
  float dt = (float)dtMs;
  m_ms += dt;
  // Écran noir au bout du délai : lumière coupée, plus d'animation.
  uint32_t off = saverOffMs(s.offAfter);
  if (off && m_ms >= (float)off) {
    if (!m_dark) {
      m_dark = true;
      setLight(0);
      return true;  // une dernière image, noire
    }
    return false;
  }
  // Lumière : de la lumière normale vers le niveau de veille.
  float target = (float)m_saved * (float)clamp(s.brightness, 0, 100) / 100.0f;
  float k = easeInOutCubic(saturate(m_ms / kFadeMs));
  setLight((uint8_t)max(1.0f, lerp((float)m_saved, target, k)));

  // Animation à ~15 images/s.
  m_frameMs += dt;
  if (m_frameMs < kFrameMs && m_w > 0) return false;
  float step = m_frameMs;
  m_frameMs = 0;
  float w, h;
  blockSize(s, showTime, now, clock, w, h);
  if (m_w == 0) {  // 1re image : position tirée dans l'écran
    m_x *= kScreenWidth - w;
    m_y *= kScreenHeight - h;
  }
  m_w = w;
  m_h = h;
  // Rebond sur les bords mêmes de l'écran.
  float maxX = kScreenWidth - w, maxY = kScreenHeight - h;
  m_x += m_vx * step;
  m_y += m_vy * step;
  if (m_x < 0) {
    m_x = -m_x;
    m_vx = -m_vx;
  }
  if (m_x > maxX) {
    m_x = max(0.0f, 2 * maxX - m_x);
    m_vx = -m_vx;
  }
  if (m_y < 0) {
    m_y = -m_y;
    m_vy = -m_vy;
  }
  if (m_y > maxY) {
    m_y = max(0.0f, 2 * maxY - m_y);
    m_vy = -m_vy;
  }
  m_hue += step * 0.01f;
  if (m_hue >= 360.0f) m_hue -= 360.0f;
  for (Bubble& b : m_bubbles) {
    b.y -= b.speed * step;
    b.phase += step * 0.0015f;
    if (b.y < -b.r - 4) {
      b.y = kScreenHeight + b.r + rand01() * 40;
      b.x = rand01() * kScreenWidth;
      b.r = 6 + rand01() * 22;
    }
  }
  return true;
}

void ScreenSaver::draw(Canvas& c, const Palette& p, const ScreenSaverSettings& s, const DateTime& now,
                       const ClockSettings& clock, bool showTime) const {
  c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000);
  if (m_dark) return;
  float in = easeOutCubic(saturate(m_ms / 600.0f));
  uint8_t a = alpha(in);
  Color tint = toColor(hsvToRgb(Hsv{m_hue, 0.55f, 1.0f}));

  if (s.style == 1) {
    // Bulles qui montent doucement, aux couleurs du thème.
    for (int i = 0; i < kBubbles; i++) {
      const Bubble& b = m_bubbles[i];
      float x = b.x + fsin(b.phase) * 8.0f;
      if (!c.intersects((int)(x - b.r - 2), (int)(b.y - b.r - 2), (int)(b.r * 2 + 4), (int)(b.r * 2 + 4))) continue;
      Color col = (i % 3 == 0) ? p.accent : (i % 3 == 1 ? tint : p.text);
      c.fillCircle(x, b.y, b.r, col, (uint8_t)(a * 0.22f));
      c.strokeCircle(x, b.y, b.r, 1.2f, col, (uint8_t)(a * 0.6f));
      c.fillCircle(x - b.r * 0.35f, b.y - b.r * 0.35f, b.r * 0.18f, 0xFFFF, (uint8_t)(a * 0.5f));
    }
    if (!showTime) return;
  }

  if (m_w == 0) return;  // position pas encore tirée
  // Le bloc (m_x, m_y, m_w, m_h) touche exactement les bords en rebondissant.
  float cx = m_x + m_w / 2;
  if (s.style == 0 || (s.style == 2 && !showTime)) {
    // Logo en haut du bloc, nom dessous, de couleur changeante.
    FirstRun::drawLogo(c, cx, m_y + kLogo / 2, kLogo, a);
    c.drawTextCentered("LiteWorks", (int)(cx + 0.5f), (int)(m_y + kLogo + kLogoGap + 0.5f), 2, tint, a);
    return;
  }
  // Horloge flottante (style Horloge, ou petite horloge sur les bulles).
  char hm[12];
  formatHourMinute(hm, now, clock);
  int scale = s.style == 1 ? 3 : 5;
  int ty = (int)(m_y + 0.5f);
  c.drawTextCentered(hm, (int)(cx + 0.5f), ty, scale, s.style == 1 ? p.text : tint, a);
  char date[40];
  formatDate(date, sizeof(date), now, 1);
  c.drawTextCentered(date, (int)(cx + 0.5f), ty + 7 * scale + 6, 1, p.textDim, a);
}

}  // namespace lw
