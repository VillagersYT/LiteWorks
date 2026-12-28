#include "ui/launcher.h"

#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

static constexpr float kTileSmall = 76.0f;
static constexpr float kTileBig = 112.0f;
static constexpr float kTileSpacing = 104.0f;
static constexpr float kTileCenterY = 106.0f;
static constexpr float kIntroStaggerMs = 70.0f;
static constexpr float kIntroDurationMs = 520.0f;
static constexpr float kEdgeBump = 4.0f;

void Launcher::init(App* const* apps, int count, const Clock* clock, const ClockSettings* clockSettings,
                    const UiSettings* ui, BatteryMonitor* battery) {
  m_batteryMonitor = battery;
  m_apps = apps;
  m_count = count;
  m_clock = clock;
  m_clockSettings = clockSettings;
  m_ui = ui;
  m_selected = 0;
  m_scroll.snap(0);
  m_introMs = 0;
  refreshBattery();
}

void Launcher::setApps(App* const* apps, int count, int keep) {
  m_apps = apps;
  m_count = count;
  m_selected = clamp(keep >= 0 ? keep : m_selected, 0, max(count - 1, 0));
  m_scroll.snap((float)m_selected);
}

void Launcher::refreshBattery() {
  m_battery = m_batteryMonitor->percent();
  m_charging = m_batteryMonitor->plugged();
}

bool Launcher::update(const Input& in, uint32_t dtMs, Shell& shell) {
  bool redraw = false;

  float introTotal = kIntroDurationMs + kIntroStaggerMs * (float)m_count + 200.0f;
  if (m_introMs < introTotal) {
    m_introMs += (float)dtMs;
    redraw = true;
  }

  if (in.pressed(Key::Left)) {
    if (m_selected > 0) {
      m_selected--;
    } else {
      m_scroll.velocity -= kEdgeBump;  // petit rebond en bout de liste
    }
  }
  if (in.pressed(Key::Right)) {
    if (m_selected < m_count - 1) {
      m_selected++;
    } else {
      m_scroll.velocity += kEdgeBump;
    }
  }
  // Touches 1 à 9 : glisse jusqu'à l'app n ; si on y est déjà, l'ouvre.
  static constexpr Key kDigits[9] = {Key::One, Key::Two,   Key::Three, Key::Four, Key::Five,
                                     Key::Six, Key::Seven, Key::Eight, Key::Nine};
  for (int d = 0; d < 9 && d < m_count; d++) {
    if (!in.pressed(kDigits[d])) continue;
    if (m_selected == d && m_scroll.settled()) {
      shell.openApp(d);
    } else {
      m_selected = d;
    }
  }

  // Ressort réglé selon la vitesse des animations choisie.
  float scale = shell.animScale();
  m_scroll.stiffness = 240.0f / (scale * scale);
  m_scroll.damping = 27.0f / scale;
  m_scroll.target = (float)m_selected;
  if (m_scroll.step((float)dtMs * 0.001f)) redraw = true;

  if (in.confirm() && m_count > 0) shell.openApp(m_selected);

  int minute = m_clockOn && m_clockSettings->statusBar ? m_clock->now().minute : -1;
  if (minute != m_lastMinute) {
    m_lastMinute = minute;
    redraw = true;
  }

  // Batterie : l'estimateur (Shell) signale quand l'affichage doit changer.
  if (m_batteryMonitor->takeChanged()) {
    refreshBattery();
    redraw = true;
  }
  return redraw;
}

float Launcher::introProgress(int index) const {
  return saturate((m_introMs - (float)index * kIntroStaggerMs) / kIntroDurationMs);
}

Launcher::TileGeometry Launcher::geometry(int index) const {
  float offset = (float)index - m_scroll.value;
  float focus = easeOutCubic(saturate(1.0f - absf(offset)));
  float intro = introProgress(index);
  TileGeometry g;
  g.size = lerp(kTileSmall, kTileBig, focus);
  g.cx = 160.0f + offset * kTileSpacing;
  g.cy = kTileCenterY - focus * 4.0f + (1.0f - easeOutBack(intro)) * 60.0f;
  g.focus = focus;
  g.opacity = clamp(1.4f - absf(offset) * 0.35f, 0.35f, 1.0f) * saturate(intro * 2.0f);
  return g;
}

RectF Launcher::tileRect(int index) const {
  TileGeometry g = geometry(index);
  return RectF{g.cx - g.size * 0.5f, g.cy - g.size * 0.5f, g.size, g.size};
}

void Launcher::drawTile(Canvas& c, const Palette& p, int index) const {
  TileGeometry g = geometry(index);
  float half = g.size * 0.5f;
  if (g.cx + half + 8 < 0 || g.cx - half - 8 > kScreenWidth || g.opacity <= 0) return;
  float x = g.cx - half, y = g.cy - half, r = g.size * kTileRadiusRatio;
  const App* app = m_apps[index];

  c.fillRoundRect(x + 2, y + 7, g.size, g.size, r, 0x0000, alpha(g.opacity * 0.28f));
  if (g.focus > 0.01f) {
    c.strokeRoundRect(x - 5, y - 5, g.size + 10, g.size + 10, r + 5, 2.5f, p.text, alpha(g.focus * g.opacity));
  }
  c.fillRoundRect(x, y, g.size, g.size, r, app->tint(), alpha(g.opacity));
  // Reflet doux sur le haut de la tuile.
  c.fillRoundRect(x + g.size * 0.08f, y + g.size * 0.05f, g.size * 0.84f, g.size * 0.42f, r * 0.8f, 0xFFFF,
                  alpha(g.opacity * 0.12f));
  app->drawIcon(c, g.cx, g.cy, g.size * 0.5f, alpha(g.opacity));
}

void Launcher::drawStatusBar(Canvas& c, const Palette& p) const {
  if (!c.intersects(0, 0, kScreenWidth, 22)) return;
  if (m_ui->showName) c.drawText("LiteWorks", 10, 8, 1, p.text, 230);
  if (m_clockOn && m_clockSettings->statusBar) {
    char time[8];
    formatHourMinute(time, m_clock->now(), *m_clockSettings);
    if (m_clock->stale()) {
      // Heure à vérifier : atténuée, suivie d'un « ? ».
      int w = Canvas::textWidth(time, 1);
      c.drawText(time, 160 - (w + 8) / 2, 8, 1, p.textDim);
      c.drawText("?", 160 - (w + 8) / 2 + w + 3, 8, 1, p.accent);
    } else {
      c.drawTextCentered(time, 160, 8, 1, p.text);
    }
  }

  if (m_battery < 0 || m_ui->battery == 2) return;

  // Batterie : contour, borne, niveau.
  float bx = 286, by = 6;
  c.strokeRoundRect(bx, by, 24, 12, 3, 1.5f, p.text, 210);
  c.fillRect((int)bx + 24, (int)by + 4, 2, 4, p.text, 210);
  float level = saturate((float)m_battery / 100.0f);
  Color fill = m_battery <= 15 && !m_charging ? rgb565(255, 80, 80) : p.accent;
  if (level > 0) c.fillRoundRect(bx + 3, by + 3, 18 * level, 6, 1.5f, fill);
  if (m_charging) {
    // Éclair au centre de la batterie : liseré sombre pour rester lisible
    // sur le niveau comme sur le fond.
    // Dessiné au pixel près (8 lignes) : net à cette taille, contrairement à
    // des traits vectoriels.
    static const uint8_t kBolt[8] = {0x0C, 0x18, 0x30, 0x7C, 0x18, 0x30, 0x60, 0xC0};  // bits 7..2
    auto on = [](int x, int y) { return y >= 0 && y < 8 && x >= 0 && x < 8 && (kBolt[y] >> (7 - x)) & 1; };
    int ox = (int)bx + 8, oy = (int)by + 2;
    for (int y = -1; y <= 8; y++) {
      for (int x = -1; x <= 8; x++) {
        if (on(x, y)) {
          c.fillRect(ox + x, oy + y, 1, 1, 0xFFFF);
        } else if (on(x - 1, y) || on(x + 1, y) || on(x, y - 1) || on(x, y + 1)) {
          c.fillRect(ox + x, oy + y, 1, 1, 0x0000, 110);  // liseré
        }
      }
    }
  }
  if (m_ui->battery == 1) return;  // icône seule

  char label[6];
  int n = 0, value = clamp(m_battery, 0, 100);
  if (value >= 100) label[n++] = '1';
  if (value >= 10) label[n++] = (char)('0' + (value / 10) % 10);
  label[n++] = (char)('0' + value % 10);
  label[n++] = '%';
  label[n] = 0;
  c.drawText(label, (int)bx - 6 - Canvas::textWidth(label, 1), 8, 1, p.textDim, 220);
}

void Launcher::drawCaption(Canvas& c, const Palette& p) const {
  if (m_count == 0 || !m_ui->showCaption || !c.intersects(0, 166, kScreenWidth, 48)) return;
  int nearest = clamp((int)(m_scroll.value + 0.5f), 0, m_count - 1);
  float distance = absf(m_scroll.value - (float)nearest);
  float visible = saturate(1.0f - distance * 2.5f) * saturate((m_introMs - 250.0f) / 400.0f);
  if (visible <= 0) return;
  int lift = (int)((1.0f - visible) * 8.0f);
  const App* app = m_apps[nearest];
  float cardW = (float)max(Canvas::textWidth(app->name(), 2), Canvas::textWidth(app->description(), 1)) + 36;
  drawGlass(c, p, 160 - cardW * 0.5f, 168, cardW, 44, -1, saturate((m_introMs - 250.0f) / 400.0f));
  c.drawTextCentered(app->name(), 160, 176 + lift, 2, p.text, alpha(visible));
  c.drawTextCentered(app->description(), 160, 199 + lift, 1, p.textDim, alpha(visible * 0.9f));
}

void Launcher::drawPageDots(Canvas& c, const Palette& p) const {
  if (m_count <= 1 || !m_ui->showDots || !c.intersects(0, 220, kScreenWidth, 10)) return;
  const float gap = 6.0f, dot = 6.0f, stretch = 12.0f;
  float widths[16];
  int count = min(m_count, 16);
  float total = gap * (float)(count - 1);
  for (int i = 0; i < count; i++) {
    float focus = saturate(1.0f - absf((float)i - m_scroll.value));
    widths[i] = dot + stretch * focus;
    total += widths[i];
  }
  float x = 160.0f - total * 0.5f;
  float opacity = saturate((m_introMs - 300.0f) / 400.0f);
  for (int i = 0; i < count; i++) {
    float focus = (widths[i] - dot) / stretch;
    Color color = mix(p.textDim, p.text, focus);
    c.fillRoundRect(x, 222, widths[i], dot, dot * 0.5f, color, alpha(opacity * (0.55f + 0.45f * focus)));
    x += widths[i] + gap;
  }
}

void Launcher::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  drawStatusBar(c, p);
  int nearest = clamp((int)(m_scroll.value + 0.5f), 0, max(m_count - 1, 0));
  for (int i = 0; i < m_count; i++) {
    if (i != nearest) drawTile(c, p, i);
  }
  if (m_count > 0) drawTile(c, p, nearest);  // la tuile active passe devant
  drawCaption(c, p);
  drawPageDots(c, p);
}

}  // namespace lw
