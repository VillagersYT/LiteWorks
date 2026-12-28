// Mémoire : retrouver les paires de cartes (dessins vectoriels). Grilles
// 4x4, 5x4 ou 6x6, coups et chrono, records (temps, coups) par grille.
#include <new>

#include "apps/minigames/mg_common.h"
#include "ui/backdrop.h"

namespace lw {

namespace {

const char* const kSizes[] = {"4x4 (8 paires)", "5x4 (10 paires)", "6x6 (18 paires)"};
const int kCols[3] = {4, 5, 6}, kRows[3] = {4, 4, 6};
enum { kActPlay = 1 };
constexpr int kMaxCards = 36, kSymbols = 18;
constexpr Color kFace = toColor(0xF8FAFC);

// Bande horizontale d'une forme pleine (losange, triangle) : tracée en
// capsules fines, ligne par ligne.
void fillShape(Canvas& c, float cx, float top, float h, float wTop, float wBottom, Color col, uint8_t a) {
  int n = max(3, (int)(h / 2.0f));
  for (int k = 0; k <= n; k++) {
    float t = (float)k / n, y = top + t * h, half = lerp(wTop, wBottom, t) * 0.5f;
    c.fillCapsule(cx - half, y, cx + half, y, h / n * 0.75f + 0.4f, col, a);
  }
}

void drawSymbol(Canvas& c, int kind, float cx, float cy, float s, uint8_t a) {
  switch (kind) {
    case 0: {  // cœur
      Color col = toColor(0xE11D48);
      c.fillCircle(cx - s * 0.12f, cy - s * 0.08f, s * 0.14f, col, a);
      c.fillCircle(cx + s * 0.12f, cy - s * 0.08f, s * 0.14f, col, a);
      fillShape(c, cx, cy - s * 0.04f, s * 0.28f, s * 0.5f, s * 0.02f, col, a);
      break;
    }
    case 1: {  // étoile
      Color col = toColor(0xEAB308);
      for (int k = 0; k < 5; k++) {
        float ang = -kPi / 2 + k * 2 * kPi / 5;
        c.fillCapsule(cx, cy, cx + fcos(ang) * s * 0.3f, cy + fsin(ang) * s * 0.3f, s * 0.07f, col, a);
      }
      c.fillCircle(cx, cy, s * 0.13f, col, a);
      break;
    }
    case 2: {  // soleil
      Color col = toColor(0xF97316);
      for (int k = 0; k < 8; k++) {
        float ang = k * kPi / 4;
        c.fillCapsule(cx + fcos(ang) * s * 0.23f, cy + fsin(ang) * s * 0.23f, cx + fcos(ang) * s * 0.32f,
                      cy + fsin(ang) * s * 0.32f, s * 0.035f, col, a);
      }
      c.fillCircle(cx, cy, s * 0.17f, toColor(0xFBBF24), a);
      break;
    }
    case 3:  // lune
      c.fillCircle(cx, cy, s * 0.25f, toColor(0x6366F1), a);
      c.fillCircle(cx + s * 0.12f, cy - s * 0.08f, s * 0.21f, kFace, a);
      break;
    case 4: {  // goutte
      Color col = toColor(0x0EA5E9);
      fillShape(c, cx, cy - s * 0.28f, s * 0.24f, s * 0.02f, s * 0.34f, col, a);
      c.fillCircle(cx, cy + s * 0.08f, s * 0.18f, col, a);
      c.fillCircle(cx - s * 0.06f, cy + s * 0.08f, s * 0.05f, 0xFFFF, (uint8_t)(a * 0.7f));
      break;
    }
    case 5: {  // feuille
      Color col = toColor(0x16A34A);
      c.fillCapsule(cx - s * 0.12f, cy + s * 0.12f, cx + s * 0.12f, cy - s * 0.12f, s * 0.15f, col, a);
      c.fillCapsule(cx - s * 0.26f, cy + s * 0.26f, cx + s * 0.12f, cy - s * 0.12f, s * 0.025f, toColor(0x14532D), a);
      break;
    }
    case 6: {  // fleur
      Color col = toColor(0xEC4899);
      for (int k = 0; k < 6; k++) {
        float ang = k * kPi / 3;
        c.fillCircle(cx + fcos(ang) * s * 0.17f, cy + fsin(ang) * s * 0.17f, s * 0.11f, col, a);
      }
      c.fillCircle(cx, cy, s * 0.1f, toColor(0xFACC15), a);
      break;
    }
    case 7: {  // note de musique
      Color col = toColor(0x7C3AED);
      c.fillCircle(cx - s * 0.1f, cy + s * 0.17f, s * 0.11f, col, a);
      c.fillCapsule(cx, cy + s * 0.17f, cx, cy - s * 0.27f, s * 0.035f, col, a);
      c.fillCapsule(cx, cy - s * 0.27f, cx + s * 0.18f, cy - s * 0.12f, s * 0.05f, col, a);
      break;
    }
    case 8: {  // éclair
      Color col = toColor(0xFACC15);
      c.fillCapsule(cx + s * 0.1f, cy - s * 0.3f, cx - s * 0.1f, cy + s * 0.02f, s * 0.07f, col, a);
      c.fillCapsule(cx - s * 0.1f, cy + s * 0.02f, cx + s * 0.1f, cy - s * 0.02f, s * 0.07f, col, a);
      c.fillCapsule(cx + s * 0.1f, cy - s * 0.02f, cx - s * 0.1f, cy + s * 0.3f, s * 0.07f, col, a);
      break;
    }
    case 9: {  // clé
      Color col = toColor(0xB45309);
      c.strokeCircle(cx - s * 0.15f, cy, s * 0.11f, s * 0.06f, col, a);
      c.fillCapsule(cx - s * 0.04f, cy, cx + s * 0.3f, cy, s * 0.045f, col, a);
      c.fillCapsule(cx + s * 0.2f, cy, cx + s * 0.2f, cy + s * 0.12f, s * 0.04f, col, a);
      c.fillCapsule(cx + s * 0.29f, cy, cx + s * 0.29f, cy + s * 0.1f, s * 0.04f, col, a);
      break;
    }
    case 10: {  // maison
      Color col = toColor(0xDC2626);
      fillShape(c, cx, cy - s * 0.3f, s * 0.2f, s * 0.04f, s * 0.6f, col, a);
      c.fillRect((int)(cx - s * 0.2f), (int)(cy - s * 0.1f), (int)(s * 0.4f), (int)(s * 0.36f), toColor(0xF59E0B), a);
      c.fillRoundRect(cx - s * 0.06f, cy + s * 0.06f, s * 0.12f, s * 0.2f, 1, toColor(0x78350F), a);
      break;
    }
    case 11: {  // arbre
      c.fillRect((int)(cx - s * 0.04f), (int)(cy + s * 0.05f), (int)(s * 0.08f) + 1, (int)(s * 0.26f), toColor(0x92400E), a);
      fillShape(c, cx, cy - s * 0.32f, s * 0.42f, s * 0.04f, s * 0.5f, toColor(0x15803D), a);
      break;
    }
    case 12: {  // poisson
      Color col = toColor(0x06B6D4);
      c.fillRoundRect(cx - s * 0.22f, cy - s * 0.12f, s * 0.36f, s * 0.24f, s * 0.12f, col, a);
      fillShape(c, cx + s * 0.2f, cy - s * 0.12f, s * 0.24f, s * 0.04f, s * 0.04f, col, a);
      c.fillCapsule(cx + s * 0.14f, cy, cx + s * 0.28f, cy - s * 0.12f, s * 0.05f, col, a);
      c.fillCapsule(cx + s * 0.14f, cy, cx + s * 0.28f, cy + s * 0.12f, s * 0.05f, col, a);
      c.fillCircle(cx - s * 0.11f, cy - s * 0.03f, s * 0.035f, toColor(0x0F172A), a);
      break;
    }
    case 13: {  // parapluie
      Color col = toColor(0x2563EB);
      c.fillCircle(cx, cy, s * 0.28f, col, a);
      c.fillRect((int)(cx - s * 0.3f), (int)cy, (int)(s * 0.6f) + 2, (int)(s * 0.3f), kFace, a);
      c.fillCapsule(cx, cy, cx, cy + s * 0.24f, s * 0.03f, toColor(0x334155), a);
      c.fillCapsule(cx, cy + s * 0.24f, cx - s * 0.08f, cy + s * 0.24f, s * 0.03f, toColor(0x334155), a);
      break;
    }
    case 14: {  // diamant
      Color col = toColor(0x14B8A6);
      fillShape(c, cx, cy - s * 0.26f, s * 0.26f, s * 0.04f, s * 0.44f, col, a);
      fillShape(c, cx, cy, s * 0.26f, s * 0.44f, s * 0.04f, col, a);
      c.fillCapsule(cx - s * 0.08f, cy - s * 0.12f, cx, cy - s * 0.2f, s * 0.025f, 0xFFFF, (uint8_t)(a * 0.7f));
      break;
    }
    case 15: {  // nuage
      Color col = toColor(0x64748B);
      c.fillCircle(cx - s * 0.12f, cy + s * 0.03f, s * 0.13f, col, a);
      c.fillCircle(cx + s * 0.04f, cy - s * 0.06f, s * 0.17f, col, a);
      c.fillCircle(cx + s * 0.18f, cy + s * 0.05f, s * 0.11f, col, a);
      c.fillRoundRect(cx - s * 0.25f, cy + s * 0.02f, s * 0.54f, s * 0.14f, s * 0.07f, col, a);
      break;
    }
    case 16: {  // champignon
      Color col = toColor(0xEF4444);
      c.fillRoundRect(cx - s * 0.08f, cy - s * 0.02f, s * 0.16f, s * 0.28f, s * 0.05f, toColor(0xFDE68A), a);
      c.fillCircle(cx, cy, s * 0.27f, col, a);
      c.fillRect((int)(cx - s * 0.3f), (int)(cy + s * 0.01f), (int)(s * 0.6f) + 2, (int)(s * 0.28f), kFace, a);
      c.fillRoundRect(cx - s * 0.08f, cy, s * 0.16f, s * 0.26f, s * 0.05f, toColor(0xFDE68A), a);
      c.fillCircle(cx - s * 0.1f, cy - s * 0.12f, s * 0.05f, 0xFFFF, a);
      c.fillCircle(cx + s * 0.1f, cy - s * 0.1f, s * 0.04f, 0xFFFF, a);
      break;
    }
    default: {  // cerises
      Color col = toColor(0xBE123C), stem = toColor(0x15803D);
      c.fillCapsule(cx - s * 0.12f, cy + s * 0.1f, cx + s * 0.04f, cy - s * 0.24f, s * 0.025f, stem, a);
      c.fillCapsule(cx + s * 0.14f, cy + s * 0.14f, cx + s * 0.04f, cy - s * 0.24f, s * 0.025f, stem, a);
      c.fillCapsule(cx + s * 0.04f, cy - s * 0.24f, cx + s * 0.18f, cy - s * 0.26f, s * 0.05f, stem, a);
      c.fillCircle(cx - s * 0.12f, cy + s * 0.14f, s * 0.12f, col, a);
      c.fillCircle(cx + s * 0.14f, cy + s * 0.17f, s * 0.12f, col, a);
      break;
    }
  }
}

class MemoGame final : public MiniGame {
 public:
  void enter(Shell&) override {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  bool playing() const override { return m_state == State::Playing; }
  void pause() override {
    if (m_state != State::Playing) return;
    m_state = State::Paused;
    m_stateMs = 0;
  }

  bool update(Shell& shell, const Input& in, uint32_t dtMs) override {
    float dt = (float)dtMs;
    m_stateMs += dt;
    if (m_state != State::Paused) {
      m_time += dt;
      for (int i = 0; i < m_count; i++) m_flipMs[i] += dt;
    }
    switch (m_state) {
      case State::Menu: {
        SettingsList::Result r = m_menu.update(in, dtMs);
        if (r.changed) buildMenu();
        if (r.action == kActPlay) newGame();
        else if (in.pressed(Key::Back) && !r.consumedBack) finish(shell);
        return true;
      }
      case State::Playing: {
        if (in.pressed(Key::Back)) {
          pause();
          return true;
        }
        if (m_started) m_playMs += dt;
        if (m_second >= 0) {
          m_waitMs += dt;
          // Paire ratée : retournée après un instant (ou dès la touche suivante).
          if (m_waitMs > 950.0f || (m_waitMs > 200.0f && in.any())) hidePair();
        }
        int x = m_cursor % m_cols, y = m_cursor / m_cols;
        if (in.pressed(Key::Left)) x = (x + m_cols - 1) % m_cols;
        if (in.pressed(Key::Right)) x = (x + 1) % m_cols;
        if (in.pressed(Key::Up)) y = (y + m_rows - 1) % m_rows;
        if (in.pressed(Key::Down)) y = (y + 1) % m_rows;
        m_cursor = y * m_cols + x;
        if (in.confirm()) pick(m_cursor);
        break;
      }
      case State::Paused:
        if (in.confirm()) m_state = State::Playing;
        else if (in.pressed(Key::Back)) toMenu();
        break;
      case State::Over:
        if (m_stateMs > 900.0f && in.confirm()) newGame();
        else if (in.pressed(Key::Back)) toMenu();
        break;
    }
    m_curX.target = (float)(m_cursor % m_cols);
    m_curY.target = (float)(m_cursor / m_cols);
    m_curX.step(dt * 0.001f);
    m_curY.step(dt * 0.001f);
    return true;
  }

  void draw(Canvas& c, const Palette& p) const override {
    drawBackdrop(c, p);
    if (m_state == State::Menu) {
      float intro = easeOutCubic(m_stateMs / 400.0f);
      drawMenuTitle(c, p, intro);
      m_menu.draw(c, p, intro);
      return;
    }
    drawBoard(c, p);
    drawSide(c, p);
    if (m_state == State::Paused) {
      drawPauseCard(c, p, saturate(m_stateMs / 180.0f));
    } else if (m_state == State::Over) {
      char line[40];
      char* q = line;
      mgAppendInt(q, m_moves);
      mgAppend(q, " coups · ");
      mgAppendTenths(q, (int)(m_playMs / 100.0f));
      if (m_record) mgAppend(q, " · Record !");
      *q = 0;
      drawCard(c, p, saturate((m_stateMs - 600.0f) / 250.0f), "Toutes trouvées !", line,
               "OK : rejouer  Retour : menu", 120, 120);
    }
  }

 private:
  enum class State : uint8_t { Menu, Playing, Paused, Over };
  static constexpr int kAreaX = 8, kAreaY = 8, kAreaW = 222, kAreaH = 224;

  void toMenu() {
    m_state = State::Menu;
    m_stateMs = 0;
    buildMenu();
  }

  void buildMenu() {
    int n = 0;
    m_items[n++] = SettingItem::button("Jouer", kActPlay);
    m_items[n++] = SettingItem::choice("Grille", &m_data2->memoSize, kSizes, 3);
    int s = clamp(m_data2->memoSize, 0, 2);
    char* q = m_statsText;
    mgAppend(q, "Records : ");
    if (m_data2->memoBestTime[s] > 0) {
      mgAppendTenths(q, m_data2->memoBestTime[s]);
      mgAppend(q, " · ");
      mgAppendInt(q, m_data2->memoBestMoves[s]);
      mgAppend(q, " coups");
    } else {
      mgAppend(q, "aucun");
    }
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
    m_menu.setViewport(100, 236);
    m_menu.setItems(m_items, n, true);
  }

  void newGame() {
    m_size = clamp(m_data2->memoSize, 0, 2);
    m_cols = kCols[m_size];
    m_rows = kRows[m_size];
    m_count = m_cols * m_rows;
    int pairs = m_count / 2;
    // Symboles tirés au hasard parmi les 18, puis cartes mélangées.
    uint8_t pool[kSymbols];
    for (int i = 0; i < kSymbols; i++) pool[i] = (uint8_t)i;
    for (int i = kSymbols - 1; i > 0; i--) {
      int j = (int)(mgRandom() % (uint32_t)(i + 1));
      uint8_t t = pool[i];
      pool[i] = pool[j];
      pool[j] = t;
    }
    for (int i = 0; i < m_count; i++) m_symbol[i] = pool[i / 2 % pairs];
    for (int i = m_count - 1; i > 0; i--) {
      int j = (int)(mgRandom() % (uint32_t)(i + 1));
      uint8_t t = m_symbol[i];
      m_symbol[i] = m_symbol[j];
      m_symbol[j] = t;
    }
    for (int i = 0; i < m_count; i++) {
      m_card[i] = kHidden;
      m_flipMs[i] = 1000.0f;
    }
    m_pairA = m_pairB = -1;
    m_first = m_second = -1;
    m_found = m_moves = 0;
    m_playMs = 0;
    m_started = m_record = false;
    m_cursor = 0;
    m_curX.snap(0);
    m_curY.snap(0);
    m_state = State::Playing;
    m_stateMs = 0;
  }

  void pick(int i) {
    if (m_second >= 0) hidePair();
    if (m_card[i] != kHidden) return;
    m_started = true;
    m_card[i] = kShown;
    m_flipMs[i] = 0;
    if (m_first < 0) {
      m_first = i;
      return;
    }
    m_moves++;
    if (m_symbol[i] == m_symbol[m_first]) {
      m_card[i] = m_card[m_first] = kFound;
      m_pairA = m_first;  // éclat de la paire, après le retournement
      m_pairB = i;
      m_matchMs = m_time;
      m_first = -1;
      m_found++;
      if (m_found * 2 == m_count) win();
    } else {
      m_second = i;
      m_waitMs = 0;
    }
  }

  void hidePair() {
    m_card[m_first] = m_card[m_second] = kHidden;
    m_flipMs[m_first] = m_flipMs[m_second] = 0;
    m_first = m_second = -1;
  }

  void win() {
    int tenths = (int)(m_playMs / 100.0f);
    int& bt = m_data2->memoBestTime[m_size];
    int& bm = m_data2->memoBestMoves[m_size];
    if (bt == 0 || tenths < bt) {
      bt = tenths;
      m_record = true;
    }
    if (bm == 0 || m_moves < bm) {
      bm = m_moves;
      m_record = true;
    }
    m_state = State::Over;
    m_stateMs = 0;
  }

  float cell() const { return min((float)kAreaW / m_cols, (float)kAreaH / m_rows); }

  void drawBoard(Canvas& c, const Palette& p) const {
    float cs = cell();
    float bw = cs * m_cols, bh = cs * m_rows;
    float ox = kAreaX + (kAreaW - bw) / 2, oy = kAreaY + (kAreaH - bh) / 2;
    float gap = cs > 40 ? 3.0f : 2.0f;
    float w = cs - 2 * gap, r = cs * 0.14f;
    for (int i = 0; i < m_count; i++) {
      float x = ox + (i % m_cols) * cs + gap, y = oy + (i / m_cols) * cs + gap;
      // Distribution : les cartes glissent depuis le bas en cascade.
      float deal = saturate((m_stateMs - i * 22.0f) / 260.0f);
      if (m_state == State::Over || m_state == State::Paused) deal = 1.0f;
      float dy = (1.0f - easeOutCubic(deal)) * 30.0f;
      if (deal <= 0) continue;
      if (!c.intersects((int)x - 4, (int)(y + dy) - 4, (int)w + 8, (int)w + 10)) continue;
      uint8_t a = alpha(deal * 1.5f);
      // Retournement : largeur en cosinus, face visible à partir de la moitié.
      float t = saturate(m_flipMs[i] / 240.0f);
      bool up = m_card[i] != kHidden;
      float k = fcos(t * kPi);  // 1 → -1
      bool faceShown = up ? k < 0 : k > 0;
      float half = w * 0.5f * absf(k);
      if (t >= 1.0f) {
        half = w * 0.5f;
        faceShown = up;
      }
      float cx = x + w / 2, cy = y + dy + w / 2;
      bool found = m_card[i] == kFound;
      float since = m_time - m_matchMs - 240.0f;
      float glow = found && (i == m_pairA || i == m_pairB) && since > 0 ? saturate(1.0f - since / 600.0f) : 0;
      c.fillRoundRect(cx - half, cy - w / 2 + 2, 2 * half, w, r, 0x0000, (uint8_t)(a * 0.3f));
      if (faceShown) {
        float pop = glow > 0 ? 1.0f + 0.08f * fsin(glow * kPi) : 1.0f;
        float hw = half * pop, hh = w * 0.5f * pop;
        if (glow > 0) c.fillRoundRect(cx - hw - 3, cy - hh - 3, 2 * hw + 6, 2 * hh + 6, r + 3, toColor(0x4ADE80), alpha(glow * 0.6f));
        c.fillRoundRect(cx - hw, cy - hh, 2 * hw, 2 * hh, r, kFace, found ? (uint8_t)(a * 0.82f) : a);
        if (half > w * 0.25f) {
          drawSymbol(c, m_symbol[i], cx, cy, w * (half / (w * 0.5f)) * pop, found ? (uint8_t)(a * 0.75f) : a);
        }
        bool wrong = m_second >= 0 && (i == m_first || i == m_second) && t >= 1.0f;
        if (wrong) c.strokeRoundRect(cx - hw, cy - hh, 2 * hw, 2 * hh, r, 2.0f, toColor(0xEF4444), 220);
      } else {
        Color back = mix(p.accent, toColor(m_info->tint), 0.5f);
        c.fillRoundRect(cx - half, cy - w / 2, 2 * half, w, r, back, a);
        if (half > 4) {
          c.strokeRoundRect(cx - half + 3, cy - w / 2 + 3, 2 * half - 6, w - 6, r * 0.7f, 1.2f, 0xFFFF, (uint8_t)(a * 0.5f));
          c.fillCircle(cx, cy, min(half, w * 0.5f) * 0.22f, 0xFFFF, (uint8_t)(a * 0.35f));
        }
      }
    }
    if (m_state == State::Playing) {
      float x = ox + m_curX.value * cs + gap - 2, y = oy + m_curY.value * cs + gap - 2;
      c.strokeRoundRect(x, y, w + 4, w + 4, r + 2, 2.2f, toColor(0xFACC15), alpha(0.7f + 0.3f * fsin(m_time * 0.008f)));
    }
  }

  void drawSide(Canvas& c, const Palette& p) const {
    const float x = 238, w = 76;
    drawGlass(c, p, x, 8, w, 150, 12);
    if (!c.intersects((int)x, 8, (int)w, 224)) return;
    char s[24];
    char* q = s;
    c.drawTextCentered("Paires", (int)(x + w / 2), 16, 1, p.textDim);
    mgAppendInt(q, m_found);
    mgAppend(q, "/");
    mgAppendInt(q, m_count / 2);
    *q = 0;
    c.drawTextCentered(s, (int)(x + w / 2), 30, 2, p.text);
    c.drawTextCentered("Coups", (int)(x + w / 2), 58, 1, p.textDim);
    q = s;
    mgAppendInt(q, m_moves);
    *q = 0;
    c.drawTextCentered(s, (int)(x + w / 2), 72, 2, p.text);
    c.drawTextCentered("Temps", (int)(x + w / 2), 100, 1, p.textDim);
    q = s;
    mgAppendTenths(q, (int)(m_playMs / 100.0f));
    *q = 0;
    c.drawTextCentered(s, (int)(x + w / 2), 116, 1, p.text);
    int bt = m_data2->memoBestTime[m_size];
    c.drawTextCentered("Record", (int)(x + w / 2), 136, 1, p.accent);
    q = s;
    if (bt > 0) mgAppendTenths(q, bt);
    else mgAppend(q, "-");
    *q = 0;
    drawGlass(c, p, x, 164, w, 30, 12);
    c.drawTextCentered(s, (int)(x + w / 2), 175, 1, p.text);
    c.drawTextCentered("OK :", (int)(x + w / 2), 204, 1, p.textDim);
    c.drawTextCentered("retourner", (int)(x + w / 2), 218, 1, p.textDim);
  }

  enum : uint8_t { kHidden = 0, kShown = 1, kFound = 2 };

  State m_state = State::Menu;
  float m_stateMs = 0, m_time = 0, m_playMs = 0, m_waitMs = 0, m_matchMs = -10000;
  SettingItem m_items[4];
  SettingsList m_menu;
  char m_statsText[48] = {};
  int m_size = 0, m_cols = 4, m_rows = 4, m_count = 16;
  uint8_t m_symbol[kMaxCards] = {}, m_card[kMaxCards] = {};
  float m_flipMs[kMaxCards] = {};
  int m_cursor = 0, m_first = -1, m_second = -1, m_found = 0, m_moves = 0, m_pairA = -1, m_pairB = -1;
  bool m_started = false, m_record = false;
  Spring m_curX, m_curY;
};

}  // namespace

void iconMemo(Canvas& c, float cx, float cy, float s, uint8_t a) {
  float w = s * 0.34f, h = s * 0.46f;
  c.fillRoundRect(cx - s * 0.38f, cy - s * 0.3f, w, h, s * 0.06f, 0xFFFF, (uint8_t)(a * 0.55f));
  c.strokeRoundRect(cx - s * 0.38f + s * 0.04f, cy - s * 0.3f + s * 0.04f, w - s * 0.08f, h - s * 0.08f, s * 0.04f,
                    s * 0.02f, 0xFFFF, a);
  c.fillRoundRect(cx + s * 0.02f, cy - s * 0.16f, w, h, s * 0.06f, kFace, a);
  drawSymbol(c, 0, cx + s * 0.02f + w / 2, cy - s * 0.16f + h / 2, w * 1.1f, a);
}

App* createMemo(void* m) {
  static_assert(sizeof(MemoGame) <= kMiniGameArena, "réserve des mini-jeux");
  return new (m) MemoGame();
}

}  // namespace lw
