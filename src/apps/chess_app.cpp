#include "apps/chess_app.h"

#include <string.h>

#include <new>

#include "platform/platform.h"
#include "ui/backdrop.h"
#include "ui/chess_pieces.h"
#include "ui/shell.h"

namespace lw {

using namespace chess;

static const char* const kModes[] = {"Contre l'ordi", "Deux joueurs", "Ordi contre ordi"};
static const char* const kColors[] = {"Blancs", "Noirs", "Au hasard"};
static const char* const kLevels[] = {"1 Débutant", "2 Novice", "3 Facile",  "4 Amateur", "5 Moyen",
                                      "6 Bon",      "7 Fort",   "8 Expert", "9 Maître",  "10 Champion"};
static const char* const kClocks[] = {"Sans", "1 min", "3 min", "5 min", "10 min", "15 min", "30 min", "60 min"};
static const int kClockMinutes[] = {0, 1, 3, 5, 10, 15, 30, 60};
static const char* const kIncrements[] = {"0 s", "1 s", "2 s", "3 s", "5 s", "10 s"};
static const int kIncrementSeconds[] = {0, 1, 2, 3, 5, 10};
static const char* const kBoards[] = {"Thème", "Bois", "Vert", "Bleu", "Marbre", "Corail"};
static const char* const kPieceStyles[] = {"Classiques", "Lettres"};
static const char* const kSideNames[2] = {"Blancs", "Noirs"};

enum {
  kActResume = 1,
  kActNew,
  kActContinue,
  kActUndo,
  kActHint,
  kActFlip,
  kActDraw,
  kActResign,
  kActRestart,
  kActMenu,
};

static constexpr Color kLastMove = toColor(0xF2D94E);
static constexpr Color kHintColor = toColor(0x34D399);
static constexpr Color kCheckColor = toColor(0xEF4444);

static void appendText(char*& q, const char* s) {
  while (*s) *q++ = *s++;
}

static void appendInt(char*& q, int v) {
  if (v < 0) {
    *q++ = '-';
    v = -v;
  }
  char d[10];
  int n = 0;
  do {
    d[n++] = (char)('0' + v % 10);
    v /= 10;
  } while (v > 0 && n < 9);
  while (n > 0) *q++ = d[--n];
}

static void formatClock(char* out, int ms) {
  char* q = out;
  if (ms < 0) ms = 0;
  if (ms < 10000) {
    // Moins de 10 s : dixièmes.
    int tenths = (ms + 99) / 100;
    appendInt(q, tenths / 10);
    *q++ = ',';
    *q++ = (char)('0' + tenths % 10);
  } else {
    int s = (ms + 999) / 1000;
    int m = s / 60;
    appendInt(q, m);
    *q++ = ':';
    *q++ = (char)('0' + (s % 60) / 10);
    *q++ = (char)('0' + s % 10);
  }
  *q = 0;
}

// --- Icône ------------------------------------------------------------------

static App* createChess(void* arena) { return new (arena) ChessApp(); }
const ArenaApp::Info ChessApp::kTile = {"Échecs", "Contre l'ordi ou à deux", 0xB07A3C, ChessApp::icon,
                                        "Mini-jeux/Cartes et plateau", createChess};

void ChessApp::icon(Canvas& c, float cx, float cy, float size, uint8_t alpha) {
  // Petit damier en arrière-plan, roi noir et cavalier blanc devant.
  float cell = size * 0.16f;
  float x0 = cx - cell * 2, y0 = cy + size * 0.06f;
  for (int r = 0; r < 2; r++) {
    for (int f = 0; f < 4; f++) {
      if ((r + f) & 1) continue;
      c.fillRect((int)(x0 + f * cell), (int)(y0 + r * cell), (int)cell, (int)cell, 0xFFFF, (uint8_t)(alpha * 0.25f));
    }
  }
  drawChessPiece(c, kKing, 1, cx + size * 0.14f, cy - size * 0.06f, size * 0.62f, alpha);
  drawChessPiece(c, kKnight, 0, cx - size * 0.14f, cy - size * 0.02f, size * 0.62f, alpha);
}

// --- Menu -------------------------------------------------------------------

void ChessApp::enter(Shell& shell) {
  m_shell = &shell;
  GameData& g = shell.games();
  m_prefs = &g.chess;
  m_saved = &g.chessGame;
  m_stats = g.chessStats;
  m_time = 0;
  m_search.stop();
  m_thinking = false;
  m_toastMs = 0;
  if (m_saved->active && !restoreSaved()) m_saved->active = 0;
  if (!m_saved->active) {
    m_game.reset();
    m_last = Move();
    m_slideCount = 0;
    m_animMs = m_animDur = 1;
  }
  openMenu();
}

void ChessApp::openMenu() {
  m_search.stop();
  m_thinking = false;
  saveProgress();
  m_state = State::Menu;
  m_stateMs = 0;
  buildMenu(false);
}

void ChessApp::buildMenu(bool keepCursor) {
  int n = 0;
  ChessPrefs& p = *m_prefs;
  if (m_saved->active) m_items[n++] = SettingItem::button("Continuer la partie", kActResume);
  m_items[n++] = SettingItem::button("Nouvelle partie", kActNew);
  m_items[n++] = SettingItem::header("Partie");
  m_items[n++] = SettingItem::choice("Mode", &p.mode, kModes, 3);
  if (p.mode == 0) {
    m_items[n++] = SettingItem::choice("Vous jouez", &p.color, kColors, 3);
    m_items[n++] = SettingItem::choice("Niveau", &p.level, kLevels, 10);
  } else if (p.mode == 2) {
    m_items[n++] = SettingItem::choice("Niveau Blancs", &p.level, kLevels, 10);
    m_items[n++] = SettingItem::choice("Niveau Noirs", &p.level2, kLevels, 10);
  }
  m_items[n++] = SettingItem::choice("Pendule", &p.clock, kClocks, 8);
  if (p.clock > 0) m_items[n++] = SettingItem::choice("Incrément", &p.increment, kIncrements, 6);
  m_items[n++] = SettingItem::header("Aide");
  m_items[n++] = SettingItem::toggle("Coups possibles", &p.hints);
  m_items[n++] = SettingItem::toggle("Dernier coup", &p.lastMove);
  if (p.mode != 2) {
    m_items[n++] = SettingItem::toggle("Annulation (Suppr)", &p.undo);
    m_items[n++] = SettingItem::toggle("Indices (Boîte à outils)", &p.help);
    m_items[n++] = SettingItem::toggle("Promotion directe en dame", &p.autoQueen);
  }
  m_items[n++] = SettingItem::header("Affichage");
  m_items[n++] = SettingItem::choice("Plateau", &p.board, kBoards, 6);
  m_items[n++] = SettingItem::choice("Pièces", &p.pieces, kPieceStyles, 2);
  m_items[n++] = SettingItem::toggle("Coordonnées", &p.coords);
  m_items[n++] = SettingItem::toggle("Animations", &p.anim);
  if (p.mode == 1) m_items[n++] = SettingItem::toggle("Plateau qui se retourne", &p.flip);
  if (p.mode == 0) {
    const GameStats& s = m_stats[clamp((int)p.level, 0, 9)];
    char* q = m_statsText;
    appendText(q, "Niveau ");
    appendInt(q, p.level + 1);
    appendText(q, " : ");
    appendInt(q, s.wins);
    appendText(q, " V · ");
    appendInt(q, s.draws);
    appendText(q, " N · ");
    appendInt(q, s.losses);
    appendText(q, " D");
    *q = 0;
    m_items[n++] = SettingItem::header(m_statsText);
  }
  m_menu.setViewport(64, 236);
  m_menu.setItems(m_items, n, keepCursor);
}

void ChessApp::buildPause() {
  int n = 0;
  m_pauseItems[n++] = SettingItem::button("Reprendre", kActContinue);
  if (m_mode != 2 && m_prefs->undo && m_game.count() > 0) m_pauseItems[n++] = SettingItem::button("Annuler le coup", kActUndo);
  if (m_mode != 2 && m_prefs->help && humanTurn()) m_pauseItems[n++] = SettingItem::button("Indice", kActHint);
  m_pauseItems[n++] = SettingItem::button("Retourner le plateau", kActFlip);
  if (m_mode != 2) {
    m_pauseItems[n++] = SettingItem::button("Proposer la nulle", kActDraw);
    m_pauseItems[n++] = SettingItem::button("Abandonner", kActResign);
  }
  m_pauseItems[n++] = SettingItem::button("Nouvelle partie", kActRestart);
  m_pauseItems[n++] = SettingItem::button("Menu des échecs", kActMenu);
  m_pause.setViewport(52, 228);
  m_pause.setItems(m_pauseItems, n);
}

// --- Partie -----------------------------------------------------------------

void ChessApp::newGame() {
  m_search.stop();
  m_thinking = m_hintSearch = false;
  m_game.reset();
  m_mode = clamp((int)m_prefs->mode, 0, 2);
  int humanColor = 0;
  if (m_mode == 0) {
    humanColor = m_prefs->color == 2 ? (int)(platform::random() & 1) : clamp((int)m_prefs->color, 0, 1);
    m_human = 1 << humanColor;
    m_levels[0] = m_levels[1] = clamp((int)m_prefs->level, 0, 9);
  } else if (m_mode == 1) {
    m_human = 3;
  } else {
    m_human = 0;
    m_levels[0] = clamp((int)m_prefs->level, 0, 9);
    m_levels[1] = clamp((int)m_prefs->level2, 0, 9);
  }
  int minutes = kClockMinutes[clamp((int)m_prefs->clock, 0, 7)];
  m_timed = minutes > 0;
  m_clockMs[0] = m_clockMs[1] = minutes * 60000;
  m_incrementMs = kIncrementSeconds[clamp((int)m_prefs->increment, 0, 5)] * 1000;
  m_flipped = m_mode == 0 && humanColor == 1;
  m_cursor = humanColor == 1 ? square(4, 6) : square(4, 1);
  m_selected = -1;
  m_targetCount = 0;
  m_last = m_hint = Move();
  m_result = Result::Ongoing;
  m_winner = -1;
  m_inCheck = false;
  m_slideCount = 0;
  m_animMs = m_animDur = 1;
  m_lastScore = 0;
  m_sanCount = 0;
  m_sanFirst = 0;
  m_cardHidden = false;
  m_saved->active = 1;
  saveProgress();
  m_state = State::Playing;
  m_stateMs = 0;
  float x, y;
  squareOrigin(m_cursor, x, y);
  m_curX.snap(x);
  m_curY.snap(y);
}

bool ChessApp::restoreSaved() {
  ChessSaved& s = *m_saved;
  m_game.reset();
  int count = clamp((int)s.count, 0, Game::kMaxMoves);
  for (int i = 0; i < count; i++) {
    Move m = Move::unpack(s.moves[i]);
    Move legal = m_game.find(m.from, m.to, m.promo);
    if (!legal.valid() || !m_game.play(legal)) break;
  }
  m_mode = clamp((int)s.mode, 0, 2);
  m_human = s.human & 3;
  m_levels[0] = clamp((int)s.level[0], 0, 9);
  m_levels[1] = clamp((int)s.level[1], 0, 9);
  m_timed = s.timed != 0;
  m_clockMs[0] = s.clockMs[0];
  m_clockMs[1] = s.clockMs[1];
  m_incrementMs = s.incrementMs;
  m_flipped = s.flipped != 0;
  m_last = m_game.count() > 0 ? m_game.move(m_game.count() - 1) : Move();
  m_hint = Move();
  m_selected = -1;
  m_targetCount = 0;
  m_slideCount = 0;
  m_animMs = m_animDur = 1;
  m_cardHidden = false;
  m_cursor = isHuman(1) && !isHuman(0) ? square(4, 6) : square(4, 1);
  rebuildSan();
  m_result = m_game.status();
  m_inCheck = m_game.pos().inCheck();
  m_winner = -1;
  return m_result == Result::Ongoing;
}

void ChessApp::saveProgress() {
  ChessSaved& s = *m_saved;
  if (!s.active) return;
  s.mode = m_mode;
  s.human = m_human;
  s.level[0] = m_levels[0];
  s.level[1] = m_levels[1];
  s.timed = m_timed ? 1 : 0;
  s.clockMs[0] = m_clockMs[0];
  s.clockMs[1] = m_clockMs[1];
  s.incrementMs = m_incrementMs;
  s.flipped = m_flipped ? 1 : 0;
  int count = min(m_game.count(), Game::kMaxMoves);
  for (int i = 0; i < count; i++) s.moves[i] = m_game.move(i).pack();
  for (int i = count; i < s.count && i < Game::kMaxMoves; i++) s.moves[i] = 0;
  s.count = count;
}

void ChessApp::rebuildSan() {
  // Rejoue la partie pour retrouver la notation des derniers coups.
  Position p;
  p.reset();
  int count = m_game.count();
  m_sanFirst = max(0, count - kSanKeep);
  m_sanCount = 0;
  for (int i = 0; i < count; i++) {
    const Move& m = m_game.move(i);
    if (i >= m_sanFirst) toSan(p, m, m_san[m_sanCount++]);
    Undo u;
    p.make(m, u);
  }
}

bool ChessApp::humanTurn() const {
  return m_result == Result::Ongoing && isHuman(m_game.pos().side);
}

void ChessApp::toast(const char* text) {
  int n = 0;
  for (; text[n] && n < (int)sizeof(m_toast) - 1; n++) m_toast[n] = text[n];
  m_toast[n] = 0;
  m_toastMs = 1700.0f;
}

void ChessApp::playMove(const Move& m) {
  const Position& before = m_game.pos();
  int mover = before.side;
  char san[10];
  toSan(before, m, san);
  // Animation : la pièce (et la tour du roque) glissent, la pièce prise s'efface.
  m_slideCount = 0;
  uint8_t placed = (m.flags & kPromotion) ? (uint8_t)(m.promo | (mover << 3)) : before.sq[m.from];
  m_slides[m_slideCount++] = Slide{placed, m.from, m.to};
  if (m.flags & kCastle) {
    int rf = fileOf(m.to) == 6 ? m.to + 1 : m.to - 2;
    int rt = fileOf(m.to) == 6 ? m.to - 1 : m.to + 1;
    m_slides[m_slideCount++] = Slide{before.sq[rf], (uint8_t)rf, (uint8_t)rt};
  }
  m_capturedPiece = 0;
  if (m.flags & kEnPassant) {
    m_capturedSq = (uint8_t)(m.to + (mover == 0 ? -16 : 16));
    m_capturedPiece = before.sq[m_capturedSq];
  } else if (m.flags & kCapture) {
    m_capturedSq = m.to;
    m_capturedPiece = before.sq[m.to];
  }
  if (!m_game.play(m)) return;

  if (m_sanCount == kSanKeep) {
    for (int i = 1; i < kSanKeep; i++) memcpy(m_san[i - 1], m_san[i], sizeof(m_san[0]));
    m_sanCount--;
    m_sanFirst++;
  }
  memcpy(m_san[m_sanCount++], san, sizeof(san));

  if (m_timed && m_game.count() > 2) m_clockMs[mover] += m_incrementMs;
  m_last = m;
  m_hint = Move();
  m_selected = -1;
  m_targetCount = 0;
  float dx = (float)(fileOf(m.to) - fileOf(m.from)), dy = (float)(rankOf(m.to) - rankOf(m.from));
  float dist = fsqrt(dx * dx + dy * dy);
  m_animDur = m_prefs->anim ? 120.0f + 26.0f * dist : 1.0f;
  m_animMs = 0;
  afterMove();
}

void ChessApp::afterMove() {
  m_inCheck = m_game.pos().inCheck();
  Result r = m_game.status();
  if (r == Result::Ongoing) {
    if (m_inCheck) toast("Échec !");
  } else {
    endGame(r, r == Result::Checkmate ? (m_game.pos().side ^ 1) : -1);
    return;
  }
  saveProgress();
}

void ChessApp::endGame(Result r, int winner) {
  m_search.stop();
  m_thinking = m_hintSearch = false;
  m_result = r;
  m_winner = winner;
  if (m_mode == 0) {
    int human = isHuman(0) ? 0 : 1;
    GameStats& s = m_stats[m_levels[0]];
    if (winner < 0) {
      s.draws++;
    } else if (winner == human) {
      s.wins++;
    } else {
      s.losses++;
    }
  }
  m_saved->active = 0;
  m_state = State::Over;
  m_stateMs = 0;
  m_cardHidden = false;
}

void ChessApp::undoMove() {
  if (m_mode == 2 || !m_prefs->undo) return;
  if (m_game.count() == 0) {
    toast("Aucun coup à annuler");
    return;
  }
  m_search.stop();
  m_thinking = m_hintSearch = false;
  bool wasOver = m_result != Result::Ongoing;
  if (wasOver && m_mode == 0 && m_winner >= 0) {
    // Statistiques : la partie terminée est annulée.
    GameStats& s = m_stats[m_levels[0]];
    int human = isHuman(0) ? 0 : 1;
    if (m_winner == human) {
      if (s.wins > 0) s.wins--;
    } else if (s.losses > 0) {
      s.losses--;
    }
  } else if (wasOver && m_mode == 0) {
    GameStats& s = m_stats[m_levels[0]];
    if (s.draws > 0) s.draws--;
  }
  m_game.undo();
  // Contre l'ordi : revenir jusqu'à un coup de l'humain.
  if (m_mode == 0 && !isHuman(m_game.pos().side) && m_game.count() > 0) m_game.undo();
  m_last = m_game.count() > 0 ? m_game.move(m_game.count() - 1) : Move();
  m_hint = Move();
  m_selected = -1;
  m_targetCount = 0;
  m_slideCount = 0;
  m_animMs = m_animDur = 1;
  m_result = Result::Ongoing;
  m_winner = -1;
  m_inCheck = m_game.pos().inCheck();
  rebuildSan();
  m_saved->active = 1;
  saveProgress();
  m_state = State::Playing;
  m_stateMs = 0;
}

void ChessApp::startThinking(bool hint) {
  int side = m_game.pos().side;
  Search::Limits l = Search::level(hint ? 7 : m_levels[side]);
  if (hint) l.timeMs = 2500;
  if (m_timed && !hint) {
    // Pendule : une part du temps restant, plus l'incrément.
    uint32_t budget = (uint32_t)max(0, m_clockMs[side]) / 28u + (uint32_t)m_incrementMs * 3u / 4u;
    l.timeMs = clamp<uint32_t>(budget, 150u, l.timeMs);
  }
  m_search.start(m_game, l, platform::millis(), platform::random());
  m_thinking = true;
  m_hintSearch = hint;
  m_thinkMs = 0;
}

void ChessApp::requestHint() {
  if (!m_prefs->help || !humanTurn() || m_mode == 2) return;
  if (m_thinking) return;
  startThinking(true);
}

void ChessApp::offerDraw() {
  if (m_mode == 1) {
    m_ask = Ask::DrawOffer;
    m_askChoice = 0;
    m_state = State::Confirm;
    m_stateMs = 0;
    return;
  }
  // L'ordi accepte s'il est moins bien, ou si la partie est équilibrée et longue.
  int s = m_lastScore;
  if (s <= -120 || (s > -25 && s < 25 && m_game.count() >= 60) || m_game.pos().insufficientMaterial()) {
    m_state = State::Playing;
    endGame(Result::DrawAgreed, -1);
  } else {
    m_state = State::Playing;
    toast("L'ordi refuse la nulle");
  }
}

bool ChessApp::cannotMate(int side) const {
  const Position& p = m_game.pos();
  int minors = 0;
  for (int s = 0; s < 128; s++) {
    if (s & 0x88) {
      s += 7;
      continue;
    }
    uint8_t q = p.sq[s];
    if (!q || colorOf(q) != side) continue;
    int t = typeOf(q);
    if (t == kPawn || t == kRook || t == kQueen) return false;
    if (t == kKnight || t == kBishop) minors++;
  }
  return minors <= 1;
}

void ChessApp::selectSquare(int sq) {
  const Position& pos = m_game.pos();
  m_selected = -1;
  m_targetCount = 0;
  uint8_t piece = pos.sq[sq];
  if (!piece || colorOf(piece) != pos.side) return;
  Move list[256];
  int n = pos.legalMoves(list);
  for (int i = 0; i < n; i++) {
    if (list[i].from != sq) continue;
    bool dup = false;
    for (int k = 0; k < m_targetCount; k++) dup |= m_targets[k] == list[i].to;
    if (!dup && m_targetCount < 32) m_targets[m_targetCount++] = list[i].to;
  }
  if (m_targetCount > 0) {
    m_selected = sq;
  } else {
    toast("Cette pièce ne peut pas bouger");
  }
}

void ChessApp::updateBot(uint32_t dtMs) {
  bool botTurn = m_result == Result::Ongoing && !isHuman(m_game.pos().side) && !animating();
  if (!botTurn && !m_hintSearch) return;
  if (botTurn && !m_thinking) startThinking(false);
  if (!m_thinking) return;
  m_thinkMs += (float)dtMs;
  uint32_t t0 = platform::millis();
  bool done = m_search.step(t0, m_nodeBudget);
  // Tranche réglée pour ~25 ms de calcul par image : l'écran reste fluide.
  uint32_t spent = platform::millis() - t0;
  if (spent < 18) {
    m_nodeBudget = min<uint32_t>(m_nodeBudget + m_nodeBudget / 4 + 50, 30000);
  } else if (spent > 30) {
    m_nodeBudget = max<uint32_t>(m_nodeBudget * 3 / 4, 150);
  }
  if (!done) return;
  if (m_hintSearch) {
    m_thinking = m_hintSearch = false;
    m_hint = m_search.best();
    if (m_hint.valid()) {
      char text[32] = "Indice : ";
      toSan(m_game.pos(), m_hint, text + 9);
      toast(text);
    }
    return;
  }
  // Un petit temps de « réflexion » minimum, plus long entre deux ordis.
  float minMs = m_mode == 2 ? 650.0f : 380.0f;
  if (m_thinkMs < minMs) return;
  m_thinking = false;
  m_lastScore = m_search.score();
  Move best = m_search.best();
  if (best.valid()) playMove(best);
}

// --- Mise à jour --------------------------------------------------------------

// Retour / ON/OFF pendant la partie (Shell) : menu de pause. La pendule ne
// tourne qu'en State::Playing, la réflexion de l'ordi reprendra au retour.
void ChessApp::pause() {
  if (m_state != State::Playing && m_state != State::Promotion) return;
  m_search.stop();
  m_thinking = m_hintSearch = false;
  m_selected = -1;
  m_targetCount = 0;
  saveProgress();
  buildPause();
  m_state = State::Pause;
  m_stateMs = 0;
}

bool ChessApp::update(Shell& shell, const Input& in, uint32_t dtMs) {
  float dt = (float)dtMs;
  m_time += dt;
  m_stateMs += dt;
  bool redraw = false;
  if (m_toastMs > 0) {
    m_toastMs = max(0.0f, m_toastMs - dt);
    redraw = true;
  }
  if (m_animMs < m_animDur) {
    m_animMs = min(m_animDur, m_animMs + dt);
    redraw = true;
  }

  switch (m_state) {
    case State::Menu: {
      SettingsList::Result r = m_menu.update(in, dtMs);
      redraw |= r.redraw || m_stateMs < 500.0f;
      if (r.changed) buildMenu(true);
      if (r.action == kActNew) {
        newGame();
      } else if (r.action == kActResume) {
        m_state = State::Playing;
        m_stateMs = 0;
        float x, y;
        squareOrigin(m_cursor, x, y);
        m_curX.snap(x);
        m_curY.snap(y);
      } else if (in.pressed(Key::Back) && !r.consumedBack) {
        finish(shell);
      }
      return true;
    }
    case State::Playing: {
      if (in.pressed(Key::Back)) {  // normalement intercepté par le Shell
        pause();
        return true;
      }
      if (in.pressed(Key::Backspace) && m_mode != 2) {
        undoMove();
        return true;
      }
      if (in.pressed(Key::Toolbox)) {
        if (m_prefs->help && m_mode != 2) {
          requestHint();
        }
        redraw = true;
      }
      // Curseur (à l'écran : haut = vers le haut, quel que soit le sens du plateau).
      int df = 0, dr = 0;
      if (in.pressed(Key::Left)) df = -1;
      if (in.pressed(Key::Right)) df = 1;
      if (in.pressed(Key::Up)) dr = 1;
      if (in.pressed(Key::Down)) dr = -1;
      if (m_flipped) {
        df = -df;
        dr = -dr;
      }
      if ((df || dr) && m_mode != 2) {
        int f = (fileOf(m_cursor) + df + 8) & 7, r = (rankOf(m_cursor) + dr + 8) & 7;
        m_cursor = square(f, r);
      }
      if (in.confirm() && m_mode != 2 && humanTurn() && !animating()) {
        const Position& pos = m_game.pos();
        bool target = false;
        for (int k = 0; k < m_targetCount; k++) target |= m_targets[k] == m_cursor;
        if (m_selected >= 0 && target) {
          int movingType = typeOf(pos.sq[m_selected]);
          int lastRank = pos.side == 0 ? 7 : 0;
          if (m_thinking) {
            m_search.stop();
            m_thinking = m_hintSearch = false;
          }
          if (movingType == kPawn && rankOf(m_cursor) == lastRank && !m_prefs->autoQueen) {
            m_promoMove = m_game.find(m_selected, m_cursor, kQueen);
            m_promoChoice = 0;
            m_state = State::Promotion;
            m_stateMs = 0;
          } else {
            Move m = m_game.find(m_selected, m_cursor, kQueen);
            if (m.valid()) playMove(m);
          }
        } else if (m_selected == m_cursor) {
          m_selected = -1;
          m_targetCount = 0;
        } else {
          selectSquare(m_cursor);
        }
        redraw = true;
      }
      // Pendule : seul le camp au trait perd du temps.
      if (m_timed && m_result == Result::Ongoing && m_game.count() >= 2) {
        int side = m_game.pos().side;
        int before = m_clockMs[side];
        m_clockMs[side] -= (int)dtMs;
        if (before / 100 != m_clockMs[side] / 100 || before >= 10000) redraw = true;
        if (m_clockMs[side] <= 0) {
          m_clockMs[side] = 0;
          if (cannotMate(side ^ 1)) {
            endGame(Result::TimeoutDraw, -1);
          } else {
            endGame(Result::Timeout, side ^ 1);
          }
          return true;
        }
        if ((int)(m_time / 1000.0f) != (int)((m_time - dt) / 1000.0f)) saveProgress();
      }
      updateBot(dtMs);
      if (m_thinking) redraw = true;
      // Deux joueurs : le plateau suit le camp au trait.
      if (m_mode == 1 && m_prefs->flip && !animating() && m_result == Result::Ongoing) {
        bool want = m_game.pos().side == 1;
        if (want != m_flipped) {
          m_flipped = want;
          redraw = true;
        }
      }
      break;
    }
    case State::Promotion: {
      if (in.pressed(Key::Left)) m_promoChoice = (m_promoChoice + 3) % 4;
      if (in.pressed(Key::Right)) m_promoChoice = (m_promoChoice + 1) % 4;
      if (in.pressed(Key::Back)) {
        m_state = State::Playing;
        m_selected = -1;
        m_targetCount = 0;
      } else if (in.confirm()) {
        static const uint8_t kChoices[4] = {kQueen, kRook, kBishop, kKnight};
        Move m = m_game.find(m_promoMove.from, m_promoMove.to, kChoices[m_promoChoice]);
        m_state = State::Playing;
        if (m.valid()) playMove(m);
      }
      redraw = true;
      break;
    }
    case State::Pause: {
      SettingsList::Result r = m_pause.update(in, dtMs);
      redraw |= r.redraw || m_stateMs < 400.0f;
      switch (r.action) {
        case kActContinue:
          m_state = State::Playing;
          break;
        case kActUndo:
          undoMove();
          break;
        case kActHint:
          m_state = State::Playing;
          requestHint();
          break;
        case kActFlip:
          m_flipped = !m_flipped;
          m_state = State::Playing;
          break;
        case kActDraw:
          offerDraw();
          break;
        case kActResign:
          m_ask = Ask::Resign;
          m_askChoice = 0;
          m_state = State::Confirm;
          break;
        case kActRestart:
          if (m_game.count() > 0 && m_result == Result::Ongoing) {
            m_ask = Ask::NewGame;
            m_askChoice = 0;
            m_state = State::Confirm;
          } else {
            newGame();
          }
          break;
        case kActMenu:
          openMenu();
          break;
        default:
          // Retour depuis la pause : menu des échecs (partie sauvegardée,
          // « Continuer la partie ») : deux Retour suffisent pour sortir du jeu.
          if (in.pressed(Key::Back) && !r.consumedBack) openMenu();
          break;
      }
      if (m_state != State::Pause) m_stateMs = 0;
      break;
    }
    case State::Confirm: {
      if (in.pressed(Key::Left) || in.pressed(Key::Right)) m_askChoice ^= 1;
      if (in.pressed(Key::Back)) {
        m_state = State::Playing;
      } else if (in.confirm()) {
        m_state = State::Playing;
        if (m_askChoice == 1) {
          if (m_ask == Ask::Resign) {
            int loser = m_mode == 0 ? (isHuman(0) ? 0 : 1) : m_game.pos().side;
            endGame(Result::Resigned, loser ^ 1);
          } else if (m_ask == Ask::DrawOffer) {
            endGame(Result::DrawAgreed, -1);
          } else {
            newGame();
          }
        } else if (m_ask == Ask::DrawOffer) {
          toast("Nulle refusée");
        }
      }
      redraw = true;
      break;
    }
    case State::Over: {
      if (in.pressed(Key::Up) || in.pressed(Key::Down)) m_cardHidden = !m_cardHidden;
      if (in.pressed(Key::Backspace) && m_mode != 2 && m_prefs->undo) {
        undoMove();
      } else if (m_stateMs > 300.0f && in.confirm()) {
        newGame();
      } else if (in.pressed(Key::Back)) {
        openMenu();
      }
      redraw |= m_stateMs < 400.0f || in.any();
      break;
    }
  }

  // Curseur à ressort.
  float x, y;
  squareOrigin(m_cursor, x, y);
  m_curX.target = x;
  m_curY.target = y;
  float s = dt * 0.001f;
  if (m_curX.step(s)) redraw = true;
  if (m_curY.step(s)) redraw = true;
  if (in.any()) redraw = true;
  return redraw;
}

// --- Dessin -------------------------------------------------------------------

void ChessApp::squareOrigin(int sq, float& x, float& y) const {
  int col = m_flipped ? 7 - fileOf(sq) : fileOf(sq);
  int row = m_flipped ? rankOf(sq) : 7 - rankOf(sq);
  x = (float)(kBoardX + col * kCell);
  y = (float)(kBoardY + row * kCell);
}

void ChessApp::boardColors(const Palette& p, Color& light, Color& dark) const {
  static const Rgb kSets[6][2] = {{0, 0},
                                  {0xF0D9B5, 0xB58863},
                                  {0xEEEED2, 0x769656},
                                  {0xDEE3E6, 0x8CA2AD},
                                  {0xE9E6DF, 0xA49F95},
                                  {0xF8E1D4, 0xD98A6E}};
  int style = clamp((int)m_prefs->board, 0, 5);
  if (style == 0) {
    light = mix(toColor(0xF2F2F2), p.accent, 0.12f);
    dark = mix(p.accent, toColor(0x404040), 0.25f);
  } else {
    light = toColor(kSets[style][0]);
    dark = toColor(kSets[style][1]);
  }
}

void ChessApp::drawBoard(Canvas& c, const Palette& p) const {
  const Position& pos = m_game.pos();
  Color light, dark;
  boardColors(p, light, dark);
  const float size = kCell * 8;
  c.fillRoundRect(kBoardX - 3 + 2, kBoardY - 3 + 3, size + 6, size + 6, 6, 0x0000, 70);
  c.fillRoundRect(kBoardX - 3, kBoardY - 3, size + 6, size + 6, 6, mix(dark, 0x0000, 0.45f));

  bool anim = animating();
  float t = anim ? easeOutCubic(m_animMs / m_animDur) : 1.0f;
  for (int row = 0; row < 8; row++) {
    int y = kBoardY + row * kCell;
    if (!c.intersects(kBoardX, y, kCell * 8, kCell)) continue;
    for (int col = 0; col < 8; col++) {
      int file = m_flipped ? 7 - col : col, rank = m_flipped ? row : 7 - row;
      int sq = square(file, rank);
      int x = kBoardX + col * kCell;
      bool isLight = ((file + rank) & 1) != 0;
      Color base = isLight ? light : dark;
      c.fillRect(x, y, kCell, kCell, base);
      if (m_prefs->lastMove && m_last.valid() && (sq == m_last.from || sq == m_last.to)) {
        c.fillRect(x, y, kCell, kCell, kLastMove, 105);
      }
      if (m_hint.valid() && (sq == m_hint.from || sq == m_hint.to)) c.fillRect(x, y, kCell, kCell, kHintColor, 120);
      if (sq == m_selected) c.fillRect(x, y, kCell, kCell, p.accent, 150);
      if (m_prefs->coords) {
        Color ink = isLight ? dark : light;
        if (col == 0) {
          char d[2] = {(char)('1' + rank), 0};
          c.drawText(d, x + 2, y + 2, 1, ink, 220);
        }
        if (row == 7) {
          char l[2] = {(char)('a' + file), 0};
          c.drawText(l, x + kCell - 7, y + kCell - 9, 1, ink, 220);
        }
      }
      if (m_inCheck && sq == pos.king[pos.side] && m_result != Result::Stalemate) {
        float pulse = 0.75f + 0.25f * fsin(m_time * 0.008f);
        c.fillCircle(x + kCell * 0.5f, y + kCell * 0.5f, kCell * 0.5f, kCheckColor, alpha(0.35f * pulse));
        c.fillCircle(x + kCell * 0.5f, y + kCell * 0.5f, kCell * 0.34f, kCheckColor, alpha(0.55f * pulse));
      }
    }
  }

  // Pièces immobiles.
  int style = m_prefs->pieces;
  float psize = kCell * 0.84f;
  for (int s = 0; s < 128; s++) {
    if (s & 0x88) {
      s += 7;
      continue;
    }
    uint8_t piece = pos.sq[s];
    if (!piece) continue;
    bool moving = false;
    for (int k = 0; k < m_slideCount && anim; k++) moving |= m_slides[k].to == s;
    if (moving) continue;
    float x, y;
    squareOrigin(s, x, y);
    drawChessPiece(c, typeOf(piece), colorOf(piece), x + kCell * 0.5f, y + kCell * 0.5f + 1.0f, psize, 255, style);
  }
  // Pièce prise qui s'efface, pièces qui glissent.
  if (anim) {
    if (m_capturedPiece) {
      float x, y;
      squareOrigin(m_capturedSq, x, y);
      float k = 1.0f - t;
      drawChessPiece(c, typeOf(m_capturedPiece), colorOf(m_capturedPiece), x + kCell * 0.5f, y + kCell * 0.5f,
                     psize * (0.7f + 0.3f * k), alpha(k), style);
    }
    for (int k = 0; k < m_slideCount; k++) {
      float fx, fy, tx, ty;
      squareOrigin(m_slides[k].from, fx, fy);
      squareOrigin(m_slides[k].to, tx, ty);
      float lift = fsin(t * kPi) * 2.0f;
      drawChessPiece(c, typeOf(m_slides[k].piece), colorOf(m_slides[k].piece), lerp(fx, tx, t) + kCell * 0.5f,
                     lerp(fy, ty, t) + kCell * 0.5f - lift, psize * (1.0f + 0.08f * fsin(t * kPi)), 255, style);
    }
  }

  // Coups possibles.
  if (m_prefs->hints && m_selected >= 0) {
    for (int k = 0; k < m_targetCount; k++) {
      float x, y;
      squareOrigin(m_targets[k], x, y);
      float cx = x + kCell * 0.5f, cy = y + kCell * 0.5f;
      if (pos.sq[m_targets[k]]) {
        c.strokeCircle(cx, cy, kCell * 0.46f, 2.4f, 0x0000, 85);
      } else {
        c.fillCircle(cx, cy, kCell * 0.15f, 0x0000, 80);
      }
    }
  }

  // Curseur.
  bool showCursor = m_mode != 2 && (m_state == State::Playing || m_state == State::Promotion);
  if (showCursor) {
    float x = m_curX.value, y = m_curY.value;
    float breathe = 0.5f + 0.5f * fsin(m_time * 0.006f);
    c.strokeRoundRect(x + 0.5f, y + 0.5f, kCell - 1, kCell - 1, 4, 3.0f, 0x0000, 90);
    c.strokeRoundRect(x + 1, y + 1, kCell - 2, kCell - 2, 3.5f, 2.0f, humanTurn() ? 0xFFFF : p.textDim,
                      alpha(0.75f + 0.25f * breathe));
  }
}

void ChessApp::drawPlayerCard(Canvas& c, const Palette& p, int side, float y) const {
  const float x = kPanelX, w = kPanelW, h = 50;
  if (!c.intersects((int)x, (int)y, (int)w, (int)h)) return;
  bool active = m_result == Result::Ongoing && m_game.pos().side == side;
  drawGlass(c, p, x, y, w, h, 10);
  if (active) c.strokeRoundRect(x, y, w, h, 10, 1.6f, p.accent, 230);

  // Pastille de couleur + nom.
  c.fillCircle(x + 9, y + 10, 4.5f, side == 0 ? toColor(0xF6F2E8) : toColor(0x34353C));
  c.strokeCircle(x + 9, y + 10, 4.5f, 1.0f, p.text, 120);
  char name[24];
  char* q = name;
  if (m_mode == 1) {
    appendText(q, kSideNames[side]);
  } else if (isHuman(side)) {
    appendText(q, "Vous");
  } else {
    appendText(q, "Ordi ");
    appendInt(q, m_levels[side] + 1);
  }
  *q = 0;
  c.drawText(name, (int)x + 17, (int)y + 6, 1, p.text);
  if (active && m_thinking && !m_hintSearch) {
    for (int i = 0; i < 3; i++) {
      float ph = fsin(m_time * 0.01f - (float)i * 0.9f);
      c.fillCircle(x + w - 22 + i * 6, y + 10 - ph * 1.5f, 1.6f, p.accent, alpha(0.5f + 0.5f * ph));
    }
  }

  // Pendule ou avantage matériel.
  if (m_timed) {
    char text[12];
    formatClock(text, m_clockMs[side]);
    Color col = m_clockMs[side] < 10000 && active ? kCheckColor : p.text;
    c.drawText(text, (int)x + 7, (int)y + 19, 2, col, active ? 255 : 170);
  } else {
    int diff = m_game.pos().material(side) - m_game.pos().material(side ^ 1);
    if (diff > 0) {
      char text[8];
      char* r = text;
      *r++ = '+';
      appendInt(r, diff / 100);
      *r = 0;
      c.drawText(text, (int)x + 7, (int)y + 21, 1, p.textDim);
    }
  }

  // Pièces prises par ce camp.
  uint8_t caps[16];
  int n = m_game.captured(side, caps);
  float step = n > 1 ? min(9.0f, (w - 16) / (float)(n - 1)) : 0;
  for (int i = 0; i < n; i++) {
    drawChessPiece(c, caps[i], side ^ 1, x + 9 + step * i, y + 41, 12.0f, 255, m_prefs->pieces);
  }
}

void ChessApp::drawMoveList(Canvas& c, const Palette& p, float y, float h) const {
  const float x = kPanelX;
  if (!c.intersects((int)x, (int)y, kPanelW, (int)h)) return;
  drawGlass(c, p, x, y, kPanelW, h, 10);
  const int lineH = 10;
  int maxLines = ((int)h - 8) / lineH;
  int count = m_game.count();
  if (count == 0) {
    c.drawTextCentered("Début", (int)(x + kPanelW / 2), (int)(y + h / 2 - 4), 1, p.textDim);
    return;
  }
  int lastPair = (count - 1) / 2;
  int firstPair = max(0, lastPair - maxLines + 1);
  firstPair = max(firstPair, (m_sanFirst + 1) / 2);
  Rect saved = c.clip();
  c.setClip(Rect{(int)x + 2, (int)y + 2, kPanelW - 4, (int)h - 4}.intersected(saved));
  for (int pair = firstPair; pair <= lastPair; pair++) {
    int ly = (int)y + 5 + (pair - firstPair) * lineH;
    char num[6];
    char* q = num;
    appendInt(q, pair + 1);
    *q = 0;
    c.drawTextRight(num, (int)x + 15, ly, 1, p.textDim);
    for (int k = 0; k < 2; k++) {
      int ply = pair * 2 + k;
      if (ply >= count || ply < m_sanFirst || ply - m_sanFirst >= m_sanCount) continue;
      bool latest = ply == count - 1;
      int tx = (int)x + 19 + k * 36;
      if (latest) c.fillRoundRect((float)tx - 2, (float)ly - 1, 36, 10, 3, p.accent, 70);
      c.drawText(m_san[ply - m_sanFirst], tx, ly, 1, latest ? p.text : mix(p.text, p.textDim, 0.4f));
    }
  }
  c.setClip(saved);
}

void ChessApp::drawPanel(Canvas& c, const Palette& p) const {
  int top = m_flipped ? 0 : 1;
  drawPlayerCard(c, p, top, kBoardY - 3);
  drawMoveList(c, p, kBoardY + 52, 108);
  drawPlayerCard(c, p, top ^ 1, kBoardY + 165);
}

void ChessApp::drawStatus(Canvas& c, const Palette& p) const {
  int y = kBoardY + kCell * 8 + 8;
  if (!c.intersects(0, y - 2, kScreenWidth, 18)) return;
  char text[48];
  char* q = text;
  const Position& pos = m_game.pos();
  if (m_result != Result::Ongoing) {
    appendText(q, "Partie terminée");
  } else if (m_thinking && m_hintSearch) {
    appendText(q, "Recherche d'un indice...");
  } else if (m_thinking) {
    appendText(q, m_mode == 2 ? "Les " : "L'ordi réfléchit");
    if (m_mode == 2) {
      appendText(q, kSideNames[pos.side]);
      appendText(q, " réfléchissent");
    }
  } else if (m_mode == 0) {
    appendText(q, isHuman(pos.side) ? (m_inCheck ? "Échec ! À vous" : "À vous de jouer") : "Au tour de l'ordi");
  } else {
    appendText(q, m_inCheck ? "Échec ! Aux " : "Aux ");
    appendText(q, kSideNames[pos.side]);
  }
  *q = 0;
  c.drawText(text, kBoardX + 2, y + 2, 1, m_inCheck && m_result == Result::Ongoing ? kCheckColor : p.text);
  const char* keys = "Retour : pause";
  c.drawTextRight(keys, kScreenWidth - 6, y + 2, 1, p.textDim);
}

void ChessApp::drawCard(Canvas& c, const Palette& p, const char* title, const char* line1, const char* line2,
                        float opacity) const {
  float lift = (1.0f - easeOutCubic(opacity)) * 14.0f;
  float w = 196, h = 96, x = kBoardX + kCell * 4 - w / 2, y = 64 + lift;
  drawGlass(c, p, x, y, w, h, 16, opacity);
  c.fillRoundRect(x, y, w, h, 16, p.surface, alpha(opacity * 0.5f));
  c.strokeRoundRect(x, y, w, h, 16, 1.5f, p.accent, alpha(opacity * 0.85f));
  int cx = (int)(x + w / 2);
  c.drawTextCentered(title, cx, (int)(y + 13), 2, p.text, alpha(opacity));
  c.drawTextCentered(line1, cx, (int)(y + 42), 1, p.accent, alpha(opacity));
  c.drawTextCentered(line2, cx, (int)(y + 58), 1, p.text, alpha(opacity));
  const char* keys = m_state == State::Over ? "OK : rejouer  Retour : menu" : "";
  c.drawTextCentered(keys, cx, (int)(y + 78), 1, p.textDim, alpha(opacity));
}

void ChessApp::drawPromotion(Canvas& c, const Palette& p) const {
  static const uint8_t kChoices[4] = {kQueen, kRook, kBishop, kKnight};
  static const char* const kNames[4] = {"Dame", "Tour", "Fou", "Cavalier"};
  float o = saturate(m_stateMs / 160.0f);
  float w = 176, h = 82, x = kBoardX + kCell * 4 - w / 2, y = 70 + (1.0f - easeOutCubic(o)) * 10;
  drawGlass(c, p, x, y, w, h, 14, o);
  c.strokeRoundRect(x, y, w, h, 14, 1.5f, p.accent, alpha(o * 0.85f));
  c.drawTextCentered("Promotion", (int)(x + w / 2), (int)y + 7, 1, p.text, alpha(o));
  int side = m_game.pos().side;
  for (int i = 0; i < 4; i++) {
    float cx = x + 26 + i * 41.0f, cy = y + 40;
    bool sel = i == m_promoChoice;
    if (sel) c.fillRoundRect(cx - 18, cy - 18, 36, 36, 8, p.accent, alpha(o * 0.6f));
    drawChessPiece(c, kChoices[i], side, cx, cy, sel ? 32.0f : 26.0f, alpha(o), m_prefs->pieces);
  }
  c.drawTextCentered(kNames[m_promoChoice], (int)(x + w / 2), (int)(y + h - 13), 1, p.accent, alpha(o));
}

void ChessApp::drawMenuScreen(Canvas& c, const Palette& p) const {
  float intro = easeOutCubic(m_stateMs / 400.0f);
  c.drawTextCentered("ÉCHECS", 160, (int)(12 - (1.0f - intro) * 10), 4, p.accent, alpha(intro));
  // Rangée de pièces qui ondule sous le titre.
  static const uint8_t kRow[6] = {kRook, kKnight, kBishop, kQueen, kKing, kPawn};
  for (int i = 0; i < 6; i++) {
    float x = 160 + (i - 2.5f) * 24.0f;
    float y = 50 + fsin(m_time * 0.004f - (float)i * 0.7f) * 2.0f;
    drawChessPiece(c, kRow[i], i & 1, x, y, 20, alpha(intro), m_prefs->pieces);
  }
  m_menu.draw(c, p, intro);
}

void ChessApp::draw(Canvas& c, const Palette& p) const {
  drawBackdrop(c, p);
  if (m_state == State::Menu) {
    drawMenuScreen(c, p);
    return;
  }
  drawBoard(c, p);
  drawPanel(c, p);
  drawStatus(c, p);

  if (m_toastMs > 0 && m_state == State::Playing) {
    float o = saturate(m_toastMs / 250.0f) * saturate((1700.0f - m_toastMs) / 150.0f);
    int w = Canvas::textWidth(m_toast, 1) + 20;
    float x = kBoardX + kCell * 4 - w / 2.0f, y = kBoardY + kCell * 4 - 11;
    c.fillRoundRect(x, y, (float)w, 22, 11, 0x0000, alpha(o * 0.72f));
    c.drawTextCentered(m_toast, kBoardX + kCell * 4, (int)y + 7, 1, 0xFFFF, alpha(o));
  }

  switch (m_state) {
    case State::Promotion:
      drawPromotion(c, p);
      break;
    case State::Pause: {
      float o = saturate(m_stateMs / 180.0f);
      c.fillRect(0, 0, kScreenWidth, kScreenHeight, 0x0000, alpha(o * 0.45f));
      c.drawTextCentered("Pause", 160, 22, 2, 0xFFFF, alpha(o));
      m_pause.draw(c, p, o);
      break;
    }
    case State::Confirm: {
      float o = saturate(m_stateMs / 160.0f);
      const char* title = m_ask == Ask::Resign ? "Abandonner ?" : (m_ask == Ask::NewGame ? "Recommencer ?" : "Nulle ?");
      char line[40];
      char* q = line;
      if (m_ask == Ask::DrawOffer) {
        appendText(q, "Les ");
        appendText(q, kSideNames[m_game.pos().side ^ 1]);
        appendText(q, " acceptent ?");
      } else {
        appendText(q, m_ask == Ask::Resign ? "La partie sera perdue" : "La partie en cours sera perdue");
      }
      *q = 0;
      float w = 196, h = 96, x = kBoardX + kCell * 4 - w / 2, y = 64;
      drawGlass(c, p, x, y, w, h, 16, o);
      c.strokeRoundRect(x, y, w, h, 16, 1.5f, p.accent, alpha(o * 0.85f));
      c.drawTextCentered(title, (int)(x + w / 2), (int)y + 12, 2, p.text, alpha(o));
      c.drawTextCentered(line, (int)(x + w / 2), (int)y + 38, 1, p.textDim, alpha(o));
      const char* labels[2] = {m_ask == Ask::DrawOffer ? "Refuser" : "Non", m_ask == Ask::DrawOffer ? "Accepter" : "Oui"};
      for (int i = 0; i < 2; i++) {
        float bx = x + 18 + i * 84, by = y + 58;
        bool sel = i == m_askChoice;
        c.fillRoundRect(bx, by, 76, 24, 10, sel ? p.accent : p.surface, alpha(o * (sel ? 0.9f : 0.6f)));
        c.drawTextCentered(labels[i], (int)(bx + 38), (int)by + 8, 1, sel ? 0xFFFF : p.text, alpha(o));
      }
      break;
    }
    case State::Over: {
      if (m_cardHidden) break;
      const char* title = "Partie nulle";
      const char* line2 = "";
      switch (m_result) {
        case Result::Checkmate: title = "Échec et mat !"; break;
        case Result::Stalemate: line2 = "Pat : aucun coup possible"; break;
        case Result::Repetition: line2 = "Triple répétition"; break;
        case Result::FiftyMoves: line2 = "Règle des 50 coups"; break;
        case Result::Material: line2 = "Matériel insuffisant"; break;
        case Result::Timeout: title = "Temps écoulé"; break;
        case Result::TimeoutDraw: line2 = "Temps écoulé, mat impossible"; break;
        case Result::Resigned: title = "Abandon"; break;
        case Result::DrawAgreed: line2 = "D'un commun accord"; break;
        case Result::TooLong: line2 = "Partie trop longue"; break;
        default: break;
      }
      char line1[32];
      char* q = line1;
      if (m_winner < 0) {
        appendText(q, "Partie nulle");
      } else if (m_mode == 0) {
        appendText(q, isHuman(m_winner) ? "Victoire !" : "Défaite...");
      } else {
        appendText(q, "Les ");
        appendText(q, kSideNames[m_winner]);
        appendText(q, " gagnent");
      }
      *q = 0;
      char moves[32];
      if (!*line2) {
        q = moves;
        appendText(q, "En ");
        appendInt(q, (m_game.count() + 1) / 2);
        appendText(q, " coups  (Haut : plateau)");
        *q = 0;
        line2 = moves;
      }
      drawCard(c, p, title, line1, line2, saturate(m_stateMs / 260.0f));
      break;
    }
    default:
      break;
  }
}

}  // namespace lw
