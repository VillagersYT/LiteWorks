#include "apps/flashcards_app.h"

#include <string.h>

#include <new>

#include "core/font.h"
#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/shell.h"

namespace lw {

namespace {

const char kNotesName[] = "lwnotes.sav";
const char kProgressName[] = "lwcards.sav";

// Poids de tirage selon la boîte (0 : jamais vue) : une carte ratée (boîte 1)
// revient 16 fois plus souvent qu'une carte maîtrisée (boîte 5).
const int kWeights[6] = {6, 16, 8, 4, 2, 1};

constexpr float kOutMs = 260.0f;

inline bool isCont(char c) { return ((uint8_t)c & 0xC0) == 0x80; }
inline bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\r'; }

uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

void appendText(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}
void appendInt(char*& q, int v) {
  char d[8];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 7);
  while (n > 0) *q++ = d[--n];
}

// Copie (au plus `cap` - 1 octets, sans couper un caractère UTF-8).
void copyText(char* out, int cap, const char* s, int n) {
  if (n > cap - 1) {
    n = cap - 1;
    while (n > 0 && isCont(s[n])) n--;
  }
  memcpy(out, s, (size_t)n);
  out[n] = 0;
}

// Découpe `s` (n octets) en lignes d'au plus `cols` caractères, aux espaces
// si possible. Renvoie le nombre de lignes (au plus maxLines ; la dernière
// est coupée si le texte est trop long).
int wrap(const char* s, int n, int cols, int* starts, int* lens, int maxLines, int* consumed = nullptr) {
  int lines = 0, i = 0;
  while (i < n && lines < maxLines) {
    while (i < n && s[i] == ' ') i++;
    if (i >= n) break;
    int start = i, chars = 0, lastSpace = -1;
    while (i < n && chars < cols) {
      if (s[i] == ' ') lastSpace = i;
      i++;
      while (i < n && isCont(s[i])) i++;
      chars++;
    }
    int end = i;
    if (i < n && s[i] != ' ' && lastSpace > start) end = lastSpace;
    starts[lines] = start;
    lens[lines] = end - start;
    lines++;
    i = end;
  }
  while (i < n && s[i] == ' ') i++;
  if (consumed) *consumed = i;
  return lines;
}

// Texte centré sur plusieurs lignes, dans une zone de hauteur h centrée en cy.
void drawBlock(Canvas& c, const char* s, int n, int cx, int cy, int width, int maxHeight, Color color,
               uint8_t a, bool allowLarge) {
  int starts[12], lens[12];
  int scale = 2, cols = width / (font::kAdvance * 2), lineH = 20;
  int used = 0;
  int lines = wrap(s, n, cols, starts, lens, maxHeight / lineH, &used);
  // Grand texte seulement s'il tient en entier.
  bool fits = allowLarge && used >= n;
  if (!fits) {
    scale = 1;
    cols = width / font::kAdvance;
    lineH = 11;
    lines = wrap(s, n, cols, starts, lens, min(12, maxHeight / lineH));
  }
  int y = cy - lines * lineH / 2;
  for (int k = 0; k < lines; k++) {
    char buf[160];
    copyText(buf, sizeof(buf), s + starts[k], lens[k]);
    c.drawTextCentered(buf, cx, y + k * lineH + (lineH - 8 * scale) / 2, scale, color, a);
  }
}

}  // namespace

// --- Tuile ----------------------------------------------------------------------

void FlashcardsApp::icon(Canvas& c, float cx, float cy, float s, uint8_t a) {
  // Deux cartes décalées, un « ? » sur celle de devant.
  float w = s * 0.5f, h = s * 0.36f;
  c.fillRoundRect(cx - w / 2 + s * 0.08f, cy - h / 2 - s * 0.12f, w, h, s * 0.06f, 0xFFFF, (uint8_t)(a * 0.55f));
  c.fillRoundRect(cx - w / 2 - s * 0.05f, cy - h / 2 + s * 0.06f, w, h, s * 0.06f, 0xFFFF, a);
  float qx = cx - s * 0.05f, qy = cy + s * 0.06f;
  Color ink = toColor(0x7C3AED);
  c.fillCapsule(qx - s * 0.06f, qy - s * 0.07f, qx - s * 0.02f, qy - s * 0.1f, s * 0.025f, ink, a);
  c.fillCapsule(qx - s * 0.02f, qy - s * 0.1f, qx + s * 0.05f, qy - s * 0.07f, s * 0.025f, ink, a);
  c.fillCapsule(qx + s * 0.05f, qy - s * 0.07f, qx, qy + s * 0.0f, s * 0.025f, ink, a);
  c.fillCapsule(qx, qy, qx, qy + s * 0.03f, s * 0.025f, ink, a);
  c.fillCircle(qx, qy + s * 0.09f, s * 0.03f, ink, a);
}

const ArenaApp::Info FlashcardsApp::kTile = {
    "Fiches", "Révisions par cartes", 0x8B5CF6, FlashcardsApp::icon, "Outils",
    [](void* arena) -> App* { return new (arena) FlashcardsApp(); },
};

// --- Lecture des cartes ---------------------------------------------------------------

bool FlashcardsApp::splitLine(const char* s, int n, int& qa, int& qn, int& aa, int& an) {
  int a = 0, b = n;
  while (a < b && isSpace(s[a])) a++;
  while (b > a && isSpace(s[b - 1])) b--;
  if (b - a < 3) return false;
  int cut = -1, keep = 0;  // keep : le séparateur reste dans la question
  // 1. « ? » suivi d'une réponse : « Capitale de l'Italie ? Rome ».
  for (int i = a; i < b - 1 && cut < 0; i++) {
    if (s[i] == '?') {
      int j = i + 1;
      while (j < b && (isSpace(s[j]) || s[j] == '?')) j++;
      if (j < b) {
        while (s[i + 1] == '?') i++;
        cut = i;
        keep = 1;
      }
    }
  }
  // 2. « = », puis 3. « : ».
  for (int pass = 0; pass < 2 && cut < 0; pass++) {
    char sep = pass == 0 ? '=' : ':';
    for (int i = a; i < b && cut < 0; i++) {
      if (s[i] == sep) cut = i;
    }
  }
  if (cut < 0) return false;
  int qe = cut + keep;
  while (qe > a && isSpace(s[qe - 1])) qe--;
  int as = cut + 1;
  while (as < b && isSpace(s[as])) as++;
  if (qe <= a || as >= b) return false;
  qa = a;
  qn = qe - a;
  aa = as;
  an = b - as;
  return true;
}

void FlashcardsApp::load(Shell& shell) {
  Persistence& store = shell.persistence();
  m_storageOk = store.status() == Persistence::Status::Active;
  memset(&m_notes, 0, sizeof(m_notes));
  size_t length = 0;
  const uint8_t* data = store.readRecord(kNotesName, length);
  if (data && length == sizeof(NotesFile) && memcmp(data, "LWN1", 4) == 0) {
    memcpy(&m_notes, data, sizeof(NotesFile));
    int total = 0;
    bool ok = m_notes.count <= kMaxNotes;
    for (int i = 0; ok && i < m_notes.count; i++) total += m_notes.len[i];
    if (!ok || total != m_notes.total || total > kNotesCap) m_notes.count = 0;
  }
  memset(&m_progress, 0, sizeof(m_progress));
  memcpy(m_progress.magic, "LWC1", 4);
  data = store.readRecord(kProgressName, length);
  if (data && length == sizeof(Progress) && memcmp(data, "LWC1", 4) == 0) {
    memcpy(&m_progress, data, sizeof(Progress));
    if (m_progress.count > kProgressEntries) m_progress.count = 0;
  }
  m_progressDirty = false;
  m_loaded = true;
  buildDecks();
}

void FlashcardsApp::saveProgress(Shell& shell) {
  if (!m_progressDirty || !m_storageOk) return;
  m_progressDirty = false;
  shell.persistence().writeRecord(kProgressName, (const uint8_t*)&m_progress, sizeof(Progress));
}

// Paquets : notes du Bloc-notes dont le titre commence par « # » ou contient
// « fiche », puis paquets du site (section FICH, format FCH1).
void FlashcardsApp::buildDecks() {
  m_deckCount = 0;
  int offset = 0;
  for (int i = 0; i < m_notes.count && m_deckCount < kMaxDecks; i++) {
    const char* s = m_notes.text + offset;
    int n = m_notes.len[i];
    offset += n;
    int e = 0;
    while (e < n && s[e] != '\n') e++;
    int a = 0;
    while (a < e && isSpace(s[a])) a++;
    bool deck = a < e && s[a] == '#';
    for (int k = a; k + 5 <= e && !deck; k++) {
      deck = (s[k] | 0x20) == 'f' && (s[k + 1] | 0x20) == 'i' && (s[k + 2] | 0x20) == 'c' &&
             (s[k + 3] | 0x20) == 'h' && (s[k + 4] | 0x20) == 'e';
    }
    if (!deck) continue;
    Deck& d = m_decks[m_deckCount];
    while (a < e && (s[a] == '#' || isSpace(s[a]))) a++;
    int b = e;
    while (b > a && isSpace(s[b - 1])) b--;
    if (b > a) copyText(d.name, sizeof(d.name), s + a, b - a);
    else copyText(d.name, sizeof(d.name), "Fiches", 6);
    d.fromSite = 0;
    d.index = (uint8_t)i;
    m_deckCount++;
  }
  size_t size = 0;
  const uint8_t* p = m_shellPackage ? m_shellPackage->decks(size) : nullptr;
  if (p && size >= 8 && memcmp(p, "FCH1", 4) == 0) {
    int count = rd16(p + 4);
    for (int i = 0; i < count && m_deckCount < kMaxDecks && 8 + (size_t)(i + 1) * 32 <= size; i++) {
      const uint8_t* e = p + 8 + i * 32;
      Deck& d = m_decks[m_deckCount];
      int nl = 0;
      while (nl < 24 && e[nl]) nl++;
      copyText(d.name, sizeof(d.name), (const char*)e, nl);
      if (!d.name[0]) continue;
      d.fromSite = 1;
      d.index = (uint8_t)i;
      m_deckCount++;
    }
  }
  for (int i = 0; i < m_deckCount; i++) {
    m_deck = i;
    countProgress(m_decks[i]);
  }
  m_deck = -1;
  m_cardCount = 0;
  m_sel = clamp(m_sel, 0, max(0, m_deckCount - 1));
}

int FlashcardsApp::loadCards(int deck) {
  Deck& d = m_decks[deck];
  m_cardCount = 0;
  if (!d.fromSite) {
    int offset = 0;
    for (int i = 0; i < d.index; i++) offset += m_notes.len[i];
    const char* s = m_notes.text + offset;
    int n = m_notes.len[d.index];
    int i = 0;
    while (i < n && s[i] != '\n') i++;  // titre
    // Une carte par ligne ; une ligne qui finit par « ? » sans réponse prend
    // la ligne suivante comme réponse.
    int pendingQ = -1, pendingN = 0;
    while (i < n && m_cardCount < kMaxCards) {
      i++;
      int start = i;
      while (i < n && s[i] != '\n') i++;
      int len = i - start;
      int qa, qn, aa, an;
      if (splitLine(s + start, len, qa, qn, aa, an)) {
        Card& c = m_cards[m_cardCount++];
        c.q = s + start + qa;
        c.qn = (uint16_t)qn;
        c.a = s + start + aa;
        c.an = (uint16_t)an;
        pendingQ = -1;
        continue;
      }
      int a = 0, b = len;
      while (a < b && isSpace(s[start + a])) a++;
      while (b > a && isSpace(s[start + b - 1])) b--;
      if (b <= a) continue;
      if (pendingQ >= 0) {
        Card& c = m_cards[m_cardCount++];
        c.q = s + pendingQ;
        c.qn = (uint16_t)pendingN;
        c.a = s + start + a;
        c.an = (uint16_t)(b - a);
        pendingQ = -1;
      } else if (s[start + b - 1] == '?') {
        pendingQ = start + a;
        pendingN = b - a;
      }
    }
  } else {
    size_t size = 0;
    const uint8_t* p = m_shellPackage ? m_shellPackage->decks(size) : nullptr;
    if (!p) return 0;
    const uint8_t* e = p + 8 + d.index * 32;
    uint32_t offset = rd32(e + 24);
    int count = rd16(e + 28);
    const char* s = (const char*)p;
    uint32_t at = offset;
    for (int k = 0; k < count && m_cardCount < kMaxCards; k++) {
      uint32_t qa = at;
      while (at < size && s[at]) at++;
      if (at >= size) break;
      uint32_t qn = at - qa;
      at++;
      uint32_t aa = at;
      while (at < size && s[at]) at++;
      if (at >= size) break;
      uint32_t an = at - aa;
      at++;
      if (qn == 0 || an == 0 || qn > 400 || an > 400) continue;
      Card& c = m_cards[m_cardCount++];
      c.q = s + qa;
      c.qn = (uint16_t)qn;
      c.a = s + aa;
      c.an = (uint16_t)an;
    }
  }
  for (int k = 0; k < m_cardCount; k++) m_cards[k].hash = cardHash(d, m_cards[k].q, m_cards[k].qn);
  d.cards = (uint16_t)m_cardCount;
  return m_cardCount;
}

// Empreinte FNV-1a (nom du paquet + question), 28 bits.
uint32_t FlashcardsApp::cardHash(const Deck& d, const char* q, int qn) const {
  uint32_t h = 2166136261u;
  for (const char* s = d.name; *s; s++) h = (h ^ (uint8_t)*s) * 16777619u;
  h = (h ^ 0x1F) * 16777619u;
  for (int i = 0; i < qn; i++) h = (h ^ (uint8_t)q[i]) * 16777619u;
  return h >> 4;
}

int FlashcardsApp::boxOf(uint32_t hash) const {
  for (int i = 0; i < m_progress.count; i++) {
    if ((m_progress.entries[i] >> 4) == hash) return (int)(m_progress.entries[i] & 15);
  }
  return 0;
}

void FlashcardsApp::setBox(uint32_t hash, int box) {
  uint32_t value = (hash << 4) | (uint32_t)box;
  for (int i = 0; i < m_progress.count; i++) {
    if ((m_progress.entries[i] >> 4) == hash) {
      m_progress.entries[i] = value;
      m_progressDirty = true;
      return;
    }
  }
  if (m_progress.count < kProgressEntries) {
    m_progress.entries[m_progress.count++] = value;
  } else {
    // Plein : une ancienne entrée est remplacée (à tour de rôle).
    m_progress.entries[m_progress.clock % kProgressEntries] = value;
  }
  m_progress.clock++;
  m_progressDirty = true;
}

void FlashcardsApp::countProgress(Deck& d) {
  loadCards(m_deck);
  d.mastered = 0;
  d.seen = 0;
  d.score = 0;
  for (int k = 0; k < m_cardCount; k++) {
    int box = boxOf(m_cards[k].hash);
    if (box > 0) d.seen++;
    if (box > 1) d.score = (uint16_t)(d.score + box - 1);
    if (box >= 4) d.mastered++;
  }
}

// --- Session ------------------------------------------------------------------------------

void FlashcardsApp::startSession(int deck) {
  m_deck = deck;
  if (loadCards(deck) == 0) {
    char* q = m_toast;
    appendText(q, "Aucune carte dans ce paquet");
    *q = 0;
    m_toastMs = 1800;
    m_deck = -1;
    return;
  }
  m_length = min(kSessionMax, m_cardCount * 2);
  m_shown = 0;
  m_knew = m_missed = 0;
  m_recent[0] = m_recent[1] = m_recent[2] = -1;
  m_again = -1;
  m_screen = Screen::Card;
  m_screenMs = 0;
  nextCard();
}

int FlashcardsApp::pickCard() {
  if (m_again >= 0 && m_shown >= m_againAt) {
    int c = m_again;
    m_again = -1;
    return c;
  }
  int avoid = min(3, m_cardCount - 1);
  auto recent = [&](int k) {
    for (int r = 0; r < avoid; r++) {
      if (m_recent[r] == k) return true;
    }
    return false;
  };
  uint32_t total = 0;
  for (int k = 0; k < m_cardCount; k++) {
    if (!recent(k) && k != m_again) total += (uint32_t)kWeights[boxOf(m_cards[k].hash)];
  }
  if (total == 0) return m_cardCount > 0 ? (int)(platform::random() % (uint32_t)m_cardCount) : 0;
  uint32_t r = platform::random() % total;
  for (int k = 0; k < m_cardCount; k++) {
    if (recent(k) || k == m_again) continue;
    uint32_t w = (uint32_t)kWeights[boxOf(m_cards[k].hash)];
    if (r < w) return k;
    r -= w;
  }
  return 0;
}

void FlashcardsApp::nextCard() {
  m_card = pickCard();
  m_recent[2] = m_recent[1];
  m_recent[1] = m_recent[0];
  m_recent[0] = m_card;
  m_shown++;
  m_flipped = false;
  m_flip.snap(0);
  m_inMs = 0;
  m_outMs = -1;
  m_prevBox = m_newBox = boxOf(m_cards[m_card].hash);
}

void FlashcardsApp::grade(Shell& shell, bool knew) {
  uint32_t h = m_cards[m_card].hash;
  int box = boxOf(h);
  m_prevBox = box;
  if (knew) {
    box = box == 0 ? 2 : min(5, box + 1);
    m_knew++;
  } else {
    box = 1;
    m_missed++;
    // Revue bientôt (après 3 autres cartes, ou tout de suite s'il y en a peu).
    if (m_cardCount > 1) {
      m_again = m_card;
      m_againAt = m_shown + min(3, m_cardCount - 1);
    }
  }
  m_newBox = box;
  setBox(h, box);
  saveProgress(shell);
  m_outMs = 0;
  m_outKnew = knew;
}

// --- App ------------------------------------------------------------------------------------

void FlashcardsApp::enter(Shell& shell) {
  m_shellPackage = &shell.package();
  // Construite à l'instant (réserve) : on relit notes et progression ; sinon
  // l'état est intact (aucune autre grosse app, dont le Bloc-notes, ne s'est
  // ouverte entre-temps).
  if (!m_loaded) {
    m_screen = Screen::List;
    load(shell);
  }
  m_screenMs = 0;
}

bool FlashcardsApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs;
  m_time += dt;
  m_screenMs += dt;
  bool redraw = in.any() || m_screenMs < 450.0f;
  if (m_toastMs > 0) {
    m_toastMs = max(0.0f, m_toastMs - dt);
    redraw = true;
  }
  float s = dt * 0.001f;

  if (m_screen == Screen::List) {
    int n = m_deckCount;
    if (n > 0) {
      if (in.pressed(Key::Up)) m_sel = (m_sel + n - 1) % n;
      if (in.pressed(Key::Down)) m_sel = (m_sel + 1) % n;
      if (in.confirm()) startSession(m_sel);
    }
    if (in.pressed(Key::Back)) {
      saveProgress(shell);
      finish(shell);
      return true;
    }
    m_listHl.target = (float)m_sel;
    float view = 5.0f;
    float top = m_listScroll.target;
    if (m_sel < top) top = (float)m_sel;
    if (m_sel > top + view - 1) top = (float)m_sel - view + 1;
    m_listScroll.target = max(0.0f, top);
  } else if (m_screen == Screen::Card) {
    m_inMs += dt;
    if (m_outMs >= 0) {
      m_outMs += dt;
      redraw = true;
      if (m_outMs >= kOutMs) {
        if (m_shown >= m_length) {
          m_screen = Screen::Summary;
          m_screenMs = 0;
          countProgress(m_decks[m_deck]);
        } else {
          nextCard();
        }
      }
    } else if (in.pressed(Key::Back)) {
      // Fin anticipée : bilan si au moins une carte a été notée.
      if (m_knew + m_missed > 0) {
        m_screen = Screen::Summary;
        countProgress(m_decks[m_deck]);
      } else {
        m_screen = Screen::List;
      }
      m_screenMs = 0;
      return true;
    } else if (!m_flipped) {
      if (in.confirm() || in.pressed(Key::Down) || in.pressed(Key::Up)) {
        m_flipped = true;
        m_flip.target = 1;
      }
    } else {
      if (in.pressed(Key::Right) || in.pressed(Key::Two)) grade(shell, true);
      else if (in.pressed(Key::Left) || in.pressed(Key::One)) grade(shell, false);
      else if (in.confirm()) {
        // Retourner à nouveau (revoir la question).
        m_flip.target = m_flip.target > 0.5f ? 0.0f : 1.0f;
      }
    }
    if (m_inMs < 400.0f) redraw = true;
  } else {
    if (in.confirm()) {
      startSession(m_deck);
    } else if (in.pressed(Key::Back)) {
      m_screen = Screen::List;
      m_screenMs = 0;
      m_sel = m_deck;
    }
  }
  if (m_flip.step(s)) redraw = true;
  if (m_listScroll.step(s)) redraw = true;
  if (m_listHl.step(s)) redraw = true;
  return redraw;
}

// --- Dessin ----------------------------------------------------------------------------------

void FlashcardsApp::drawEmpty(Canvas& c, const Palette& p, float intro) const {
  drawGlass(c, p, 14, 42, 292, 160, 14, intro);
  uint8_t a = alpha(intro);
  c.drawTextCentered("Aucun paquet de fiches", 160, 54, 1, p.text, a);
  static const char* const kLines[] = {
      "Dans le Bloc-notes, créez une note :",
      "  1re ligne : # Histoire  (ou « Fiches ... »)",
      "  puis une carte par ligne :",
      "    1789 = Révolution française",
      "    Capitale de l'Italie ? Rome",
      "    Pi : 3,14159",
      "",
      "Ou créez des paquets sur le site LiteWorks",
      "(onglet Fiches), installés avec l'app.",
  };
  for (int i = 0; i < (int)(sizeof(kLines) / sizeof(kLines[0])); i++) {
    c.drawText(kLines[i], 26, 74 + i * 13, 1, i >= 3 && i <= 5 ? p.accent : p.textDim, a);
  }
}

void FlashcardsApp::drawList(Canvas& c, const Palette& p) const {
  float intro = easeOutCubic(m_screenMs / 350.0f);
  uint8_t a = alpha(intro);
  icon(c, 22, 18, 26, a);
  c.drawText("Fiches", 40, 10, 2, p.text, a);
  if (m_deckCount == 0) {
    drawEmpty(c, p, intro);
    return;
  }
  char head[24];
  char* q = head;
  appendInt(q, m_deckCount);
  appendText(q, m_deckCount > 1 ? " paquets" : " paquet");
  *q = 0;
  c.drawTextRight(head, 310, 16, 1, p.textDim, a);

  const float top = 40, rowH = 32;
  const int view = 5;
  drawGlass(c, p, 8, top - 4, 304, rowH * view + 8, 12, intro);
  Rect saved = c.clip();
  c.setClip(Rect{8, (int)top - 2, 304, (int)(rowH * view + 4)}.intersected(saved));
  float hy = top + (m_listHl.value - m_listScroll.value) * rowH;
  c.fillRoundRect(12, hy + 1, 296, rowH - 2, 8, p.accent, alpha(intro * 0.25f));
  c.strokeRoundRect(12, hy + 1, 296, rowH - 2, 8, 1.0f, p.accent, alpha(intro * 0.8f));
  for (int i = 0; i < m_deckCount; i++) {
    float y = top + ((float)i - m_listScroll.value) * rowH;
    if (y < top - rowH || y > top + rowH * view) continue;
    if (!c.intersects(0, (int)y, kScreenWidth, (int)rowH)) continue;
    const Deck& d = m_decks[i];
    c.drawText(d.name, 20, (int)y + 6, 1, p.text, a);
    char sub[48];
    q = sub;
    appendInt(q, d.cards);
    appendText(q, d.cards > 1 ? " cartes" : " carte");
    appendText(q, d.fromSite ? "  \xC2\xB7  site" : "  \xC2\xB7  Bloc-notes");
    *q = 0;
    c.drawText(sub, 20, (int)y + 18, 1, p.textDim, a);
    // Maîtrise : barre + pourcentage.
    float k = d.cards ? (float)d.score / (4.0f * (float)d.cards) : 0.0f;
    float seen = d.cards ? (float)d.seen / (float)d.cards : 0.0f;
    c.fillRoundRect(214, y + 13, 60, 6, 3, p.textDim, alpha(intro * 0.25f));
    c.fillRoundRect(214, y + 13, 60 * seen, 6, 3, p.accent, alpha(intro * 0.35f));
    c.fillRoundRect(214, y + 13, 60 * k, 6, 3, toColor(0x22C55E), a);
    char pct[8];
    q = pct;
    appendInt(q, (int)(k * 100.0f + 0.5f));
    *q++ = '%';
    *q = 0;
    c.drawTextRight(pct, 304, (int)y + 12, 1, p.text, a);
  }
  c.setClip(saved);
  c.drawTextCentered("OK : réviser   Retour : accueil", 160, 214, 1, p.textDim, a);
  c.drawTextCentered("Barre verte : progression (boîtes 1 à 5)", 160, 227, 1, p.textDim, alpha(intro * 0.7f));
}

void FlashcardsApp::drawCard(Canvas& c, const Palette& p) const {
  const Deck& d = m_decks[m_deck];
  const Card& card = m_cards[m_card];
  float intro = easeOutCubic(m_screenMs / 300.0f);

  // En-tête : paquet, progression de la session.
  if (c.intersects(0, 0, kScreenWidth, 30)) {
    c.drawText(d.name, 12, 10, 1, p.text, alpha(intro));
    char prog[24];
    char* q = prog;
    appendInt(q, min(m_shown, m_length));
    appendText(q, " / ");
    appendInt(q, m_length);
    *q = 0;
    c.drawTextRight(prog, 308, 10, 1, p.textDim, alpha(intro));
    float k = (float)(m_shown - (m_outMs >= 0 ? 0 : 1)) / (float)m_length;
    if (m_outMs >= 0) k = (float)m_shown / (float)m_length;
    c.fillRoundRect(12, 23, 296, 3, 1.5f, p.textDim, alpha(intro * 0.25f));
    c.fillRoundRect(12, 23, 296 * k, 3, 1.5f, p.accent, alpha(intro));
  }

  // Carte : arrive par le bas, se retourne, part à droite (sue) ou à gauche.
  float in = easeOutCubic(m_inMs / 320.0f);
  float out = m_outMs >= 0 ? m_outMs / kOutMs : 0.0f;
  out = out * out;
  float dx = (m_outKnew ? 1.0f : -1.0f) * out * 330.0f;
  float dy = (1.0f - in) * 24.0f;
  uint8_t a = alpha(min(in, 1.0f - out * 0.6f));
  float f = m_flip.value;
  float w = 268.0f * absf(fcos(f * kPi));
  bool back = f > 0.5f;
  float cx = 160 + dx, top = 36 + dy, h = 150;
  if (w > 4 && c.intersects((int)(cx - 140), (int)top - 2, 280, (int)h + 4)) {
    drawGlass(c, p, cx - w / 2, top, w, h, 14, (float)a / 255.0f);
    Color edge = p.accent;
    if (m_outMs >= 0) edge = m_outKnew ? toColor(0x22C55E) : toColor(0xEF4444);
    c.strokeRoundRect(cx - w / 2, top, w, h, 14, m_outMs >= 0 ? 2.5f : 1.5f, edge, a);
    // Texte seulement quand la carte est assez large (pendant le retournement).
    if (w > 200) {
      Rect saved = c.clip();
      c.setClip(Rect{(int)(cx - w / 2) + 4, (int)top + 2, (int)w - 8, (int)h - 4}.intersected(saved));
      if (!back) {
        c.drawTextCentered("QUESTION", (int)cx, (int)top + 10, 1, p.textDim, a);
        drawBlock(c, card.q, card.qn, (int)cx, (int)(top + h / 2 + 6), 248, 110, p.text, a, true);
      } else {
        int starts[2], lens[2];
        int lines = wrap(card.q, card.qn, 40, starts, lens, 2);
        for (int k = 0; k < lines; k++) {
          char buf[160];
          copyText(buf, sizeof(buf), card.q + starts[k], lens[k]);
          c.drawTextCentered(buf, (int)cx, (int)top + 8 + k * 11, 1, p.textDim, a);
        }
        c.fillRect((int)(cx - 100), (int)top + 32, 200, 1, p.textDim, (uint8_t)(a / 4));
        drawBlock(c, card.a, card.an, (int)cx, (int)(top + 32 + (h - 32) / 2), 248, 104, p.text, a, true);
      }
      c.setClip(saved);
    }
  }

  // Boîte de la carte (5 points) et changement après la réponse.
  if (c.intersects(0, 190, kScreenWidth, 14)) {
    int box = m_outMs >= 0 ? m_newBox : m_prevBox;
    for (int i = 0; i < 5; i++) {
      bool on = i < box;
      c.fillCircle(136 + i * 12, 197, 3.5f, on ? toColor(0x22C55E) : 0xFFFF, on ? 255 : 90);
    }
    c.drawTextRight(box == 0 ? "nouvelle" : "boîte", 126, 193, 1, p.textDim);
  }

  // Aide.
  if (c.intersects(0, 206, kScreenWidth, 34)) {
    if (!m_flipped) {
      c.fillRoundRect(110, 210, 100, 20, 10, p.accent, 230);
      c.drawTextCentered("OK : retourner", 160, 216, 1, 0xFFFF);
    } else {
      c.fillRoundRect(16, 210, 128, 20, 10, toColor(0xEF4444), 220);
      c.drawTextCentered("\xE2\x86\x90 Raté", 80, 216, 1, 0xFFFF);
      c.fillRoundRect(176, 210, 128, 20, 10, toColor(0x16A34A), 220);
      c.drawTextCentered("Je savais \xE2\x86\x92", 240, 216, 1, 0xFFFF);
      c.drawTextCentered("OK", 160, 216, 1, p.textDim);
    }
  }
}

void FlashcardsApp::drawSummary(Canvas& c, const Palette& p) const {
  const Deck& d = m_decks[m_deck];
  float intro = easeOutBack(min(1.0f, m_screenMs / 450.0f));
  uint8_t a = alpha(m_screenMs / 250.0f);
  float y = 46 + (1 - intro) * 20;
  drawGlass(c, p, 30, y, 260, 150, 16, (float)a / 255.0f);
  c.strokeRoundRect(30, y, 260, 150, 16, 1.5f, p.accent, a);
  c.drawTextCentered("Session terminée", 160, (int)y + 14, 2, p.text, a);
  c.drawTextCentered(d.name, 160, (int)y + 36, 1, p.textDim, a);
  char line[48];
  char* q = line;
  appendInt(q, m_knew);
  *q = 0;
  c.drawTextCentered(line, 110, (int)y + 56, 2, toColor(0x22C55E), a);
  c.drawTextCentered(m_knew > 1 ? "sues" : "sue", 110, (int)y + 76, 1, p.textDim, a);
  q = line;
  appendInt(q, m_missed);
  *q = 0;
  c.drawTextCentered(line, 210, (int)y + 56, 2, toColor(0xEF4444), a);
  c.drawTextCentered(m_missed > 1 ? "ratées" : "ratée", 210, (int)y + 76, 1, p.textDim, a);
  float k = d.cards ? (float)d.mastered / (float)d.cards : 0.0f;
  c.fillRoundRect(50, y + 98, 220, 8, 4, p.textDim, (uint8_t)(a / 4));
  c.fillRoundRect(50, y + 98, 220 * k * min(1.0f, m_screenMs / 600.0f), 8, 4, toColor(0x22C55E), a);
  q = line;
  appendInt(q, d.mastered);
  appendText(q, " / ");
  appendInt(q, d.cards);
  appendText(q, " cartes maîtrisées");
  *q = 0;
  c.drawTextCentered(line, 160, (int)y + 112, 1, p.text, a);
  c.drawTextCentered("OK : encore   Retour : paquets", 160, (int)y + 132, 1, p.textDim, a);
}

void FlashcardsApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  if (m_screen == Screen::List) drawList(c, p);
  else if (m_screen == Screen::Card) drawCard(c, p);
  else drawSummary(c, p);
  if (m_toastMs > 0) {
    int w = Canvas::textWidth(m_toast, 1) + 20;
    c.fillRoundRect(160 - w / 2.0f, 110, (float)w, 20, 10, 0x0000, 200);
    c.drawTextCentered(m_toast, 160, 116, 1, 0xFFFF);
  }
}

}  // namespace lw
