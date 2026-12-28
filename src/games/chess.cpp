#include "games/chess.h"

namespace lw::chess {

// --- Hachage (Zobrist calculé à la volée : pas de table en mémoire) --------

static inline uint32_t mix(uint32_t x) {
  x *= 0x9E3779B1u;
  x ^= x >> 15;
  x *= 0x85EBCA77u;
  x ^= x >> 13;
  x *= 0xC2B2AE3Du;
  x ^= x >> 16;
  return x;
}
static inline uint32_t zPiece(uint8_t piece, int s) { return mix((uint32_t)piece * 128u + (uint32_t)s + 1u); }
static inline uint32_t zCastle(int c) { return mix(5000u + (uint32_t)c); }
static inline uint32_t zEp(int s) { return mix(6000u + (uint32_t)s); }
static const uint32_t kZSide = 0x5BD1E995u;

static const int8_t kKnightD[8] = {33, 31, 18, 14, -33, -31, -18, -14};
static const int8_t kKingD[8] = {1, -1, 16, -16, 17, 15, -17, -15};
static const int8_t kDiagD[4] = {17, 15, -17, -15};
static const int8_t kOrthD[4] = {1, -1, 16, -16};

static inline bool off(int s) { return (s & 0x88) != 0; }
static inline int absInt(int v) { return v < 0 ? -v : v; }
static inline int maxInt(int a, int b) { return a > b ? a : b; }

// --- Coups ------------------------------------------------------------------

static inline int to64(int s) { return rankOf(s) * 8 + fileOf(s); }
static inline int from64(int s) { return (s >> 3) * 16 + (s & 7); }

uint16_t Move::pack() const {
  uint16_t v = (uint16_t)(to64(from) | (to64(to) << 6));
  if (promo) v |= (uint16_t)(((promo - kKnight) & 3) << 12) | (uint16_t)(1u << 14);
  return v;
}

Move Move::unpack(uint16_t v) {
  Move m;
  m.from = (uint8_t)from64(v & 63);
  m.to = (uint8_t)from64((v >> 6) & 63);
  m.promo = (v & (1u << 14)) ? (uint8_t)(kKnight + ((v >> 12) & 3)) : 0;
  return m;
}

// --- Position ---------------------------------------------------------------

void Position::reset() {
  static const uint8_t kBack[8] = {kRook, kKnight, kBishop, kQueen, kKing, kBishop, kKnight, kRook};
  for (int i = 0; i < 128; i++) sq[i] = kEmpty;
  for (int f = 0; f < 8; f++) {
    sq[square(f, 0)] = kBack[f];
    sq[square(f, 1)] = kPawn;
    sq[square(f, 6)] = kPawn | kBlackBit;
    sq[square(f, 7)] = kBack[f] | kBlackBit;
  }
  side = 0;
  castle = 15;
  ep = kNoSquare;
  halfmove = 0;
  king[0] = square(4, 0);
  king[1] = square(4, 7);
  computeHash();
}

void Position::computeHash() {
  uint32_t h = 0;
  for (int s = 0; s < 128; s++) {
    if (!off(s) && sq[s]) h ^= zPiece(sq[s], s);
  }
  h ^= zCastle(castle);
  if (ep != kNoSquare) h ^= zEp(ep);
  if (side) h ^= kZSide;
  hash = h;
}

bool Position::attacked(int s, int by) const {
  uint8_t c = (uint8_t)(by << 3);
  if (by == 0) {
    if (!off(s - 15) && sq[s - 15] == kPawn) return true;
    if (!off(s - 17) && sq[s - 17] == kPawn) return true;
  } else {
    if (!off(s + 15) && sq[s + 15] == (kPawn | kBlackBit)) return true;
    if (!off(s + 17) && sq[s + 17] == (kPawn | kBlackBit)) return true;
  }
  for (int i = 0; i < 8; i++) {
    int t = s + kKnightD[i];
    if (!off(t) && sq[t] == (kKnight | c)) return true;
    t = s + kKingD[i];
    if (!off(t) && sq[t] == (kKing | c)) return true;
  }
  for (int i = 0; i < 4; i++) {
    for (int t = s + kDiagD[i]; !off(t); t += kDiagD[i]) {
      uint8_t q = sq[t];
      if (!q) continue;
      if (q == (kBishop | c) || q == (kQueen | c)) return true;
      break;
    }
    for (int t = s + kOrthD[i]; !off(t); t += kOrthD[i]) {
      uint8_t q = sq[t];
      if (!q) continue;
      if (q == (kRook | c) || q == (kQueen | c)) return true;
      break;
    }
  }
  return false;
}

int Position::generate(Move* out, bool capturesOnly) const {
  int n = 0;
  int us = side, them = side ^ 1;
  auto add = [&](int f, int t, uint8_t flags, uint8_t promo) {
    Move& m = out[n++];
    m.from = (uint8_t)f;
    m.to = (uint8_t)t;
    m.promo = promo;
    m.flags = flags;
  };
  auto addPromos = [&](int f, int t, uint8_t flags) {
    add(f, t, flags | kPromotion, kQueen);
    if (capturesOnly) return;
    add(f, t, flags | kPromotion, kKnight);
    add(f, t, flags | kPromotion, kRook);
    add(f, t, flags | kPromotion, kBishop);
  };
  for (int s = 0; s < 128; s++) {
    if (off(s)) {
      s += 7;
      continue;
    }
    uint8_t p = sq[s];
    if (!p || colorOf(p) != us) continue;
    int t = typeOf(p);
    if (t == kPawn) {
      int dir = us == 0 ? 16 : -16;
      int r = rankOf(s);
      bool promoting = us == 0 ? r == 6 : r == 1;
      int to = s + dir;
      if (!off(to) && !sq[to]) {
        if (promoting) {
          addPromos(s, to, 0);
        } else if (!capturesOnly) {
          add(s, to, 0, 0);
          bool start = us == 0 ? r == 1 : r == 6;
          if (start && !sq[to + dir]) add(s, to + dir, kDoublePush, 0);
        }
      }
      const int sides[2] = {dir - 1, dir + 1};
      for (int k = 0; k < 2; k++) {
        int c = s + sides[k];
        if (off(c)) continue;
        if (sq[c] && colorOf(sq[c]) == them) {
          if (promoting) {
            addPromos(s, c, kCapture);
          } else {
            add(s, c, kCapture, 0);
          }
        } else if (c == ep) {
          add(s, c, kCapture | kEnPassant, 0);
        }
      }
    } else if (t == kKnight || t == kKing) {
      const int8_t* d = t == kKnight ? kKnightD : kKingD;
      for (int i = 0; i < 8; i++) {
        int c = s + d[i];
        if (off(c)) continue;
        uint8_t q = sq[c];
        if (!q) {
          if (!capturesOnly) add(s, c, 0, 0);
        } else if (colorOf(q) == them) {
          add(s, c, kCapture, 0);
        }
      }
    } else {
      for (int pass = 0; pass < 2; pass++) {
        if (pass == 0 && t == kRook) continue;
        if (pass == 1 && t == kBishop) continue;
        const int8_t* d = pass == 0 ? kDiagD : kOrthD;
        for (int i = 0; i < 4; i++) {
          for (int c = s + d[i]; !off(c); c += d[i]) {
            uint8_t q = sq[c];
            if (!q) {
              if (!capturesOnly) add(s, c, 0, 0);
              continue;
            }
            if (colorOf(q) == them) add(s, c, kCapture, 0);
            break;
          }
        }
      }
    }
  }
  if (!capturesOnly) {
    int base = us == 0 ? 0 : 0x70;
    uint8_t rook = (uint8_t)(kRook | (us << 3));
    uint8_t kingSide = us == 0 ? 1 : 4, queenSide = us == 0 ? 2 : 8;
    if ((castle & kingSide) && !sq[base + 5] && !sq[base + 6] && sq[base + 7] == rook &&
        !attacked(base + 4, them) && !attacked(base + 5, them) && !attacked(base + 6, them)) {
      add(base + 4, base + 6, kCastle, 0);
    }
    if ((castle & queenSide) && !sq[base + 1] && !sq[base + 2] && !sq[base + 3] && sq[base] == rook &&
        !attacked(base + 4, them) && !attacked(base + 3, them) && !attacked(base + 2, them)) {
      add(base + 4, base + 2, kCastle, 0);
    }
  }
  return n;
}

int Position::legalMoves(Move* out) const {
  Position p = *this;
  int n = p.generate(out, false), k = 0;
  for (int i = 0; i < n; i++) {
    Undo u;
    if (p.make(out[i], u)) {
      p.unmake(out[i], u);
      out[k++] = out[i];
    }
  }
  return k;
}

static uint8_t rightsLost(int s) {
  switch (s) {
    case 0x00: return 2;
    case 0x07: return 1;
    case 0x04: return 3;
    case 0x70: return 8;
    case 0x77: return 4;
    case 0x74: return 12;
    default: return 0;
  }
}

bool Position::make(const Move& m, Undo& u) {
  u.captured = sq[m.to];
  u.castle = castle;
  u.ep = ep;
  u.halfmove = halfmove;
  u.hash = hash;
  int us = side;
  uint8_t piece = sq[m.from];
  hash ^= zPiece(piece, m.from);
  if (m.flags & kEnPassant) {
    int cs = m.to + (us == 0 ? -16 : 16);
    u.captured = sq[cs];
    hash ^= zPiece(sq[cs], cs);
    sq[cs] = kEmpty;
  } else if (u.captured) {
    hash ^= zPiece(u.captured, m.to);
  }
  uint8_t placed = (m.flags & kPromotion) ? (uint8_t)(m.promo | (us << 3)) : piece;
  sq[m.to] = placed;
  sq[m.from] = kEmpty;
  hash ^= zPiece(placed, m.to);
  if (typeOf(piece) == kKing) {
    king[us] = m.to;
    if (m.flags & kCastle) {
      int rf, rt;
      if (fileOf(m.to) == 6) {
        rf = m.to + 1;
        rt = m.to - 1;
      } else {
        rf = m.to - 2;
        rt = m.to + 1;
      }
      uint8_t rook = sq[rf];
      sq[rt] = rook;
      sq[rf] = kEmpty;
      hash ^= zPiece(rook, rf) ^ zPiece(rook, rt);
    }
  }
  hash ^= zCastle(castle);
  castle &= (uint8_t)~(rightsLost(m.from) | rightsLost(m.to));
  hash ^= zCastle(castle);
  if (ep != kNoSquare) hash ^= zEp(ep);
  ep = kNoSquare;
  if (m.flags & kDoublePush) {
    uint8_t theirPawn = (uint8_t)(kPawn | ((us ^ 1) << 3));
    if ((!off(m.to + 1) && sq[m.to + 1] == theirPawn) || (!off(m.to - 1) && sq[m.to - 1] == theirPawn)) {
      ep = (uint8_t)(m.from + (us == 0 ? 16 : -16));
      hash ^= zEp(ep);
    }
  }
  halfmove = (typeOf(piece) == kPawn || u.captured) ? 0 : (uint8_t)(halfmove < 250 ? halfmove + 1 : 250);
  side ^= 1;
  hash ^= kZSide;
  if (attacked(king[us], side)) {
    unmake(m, u);
    return false;
  }
  return true;
}

void Position::unmake(const Move& m, const Undo& u) {
  side ^= 1;
  int us = side;
  uint8_t placed = sq[m.to];
  uint8_t piece = (m.flags & kPromotion) ? (uint8_t)(kPawn | (us << 3)) : placed;
  sq[m.from] = piece;
  if (m.flags & kEnPassant) {
    sq[m.to] = kEmpty;
    sq[m.to + (us == 0 ? -16 : 16)] = u.captured;
  } else {
    sq[m.to] = u.captured;
  }
  if (typeOf(piece) == kKing) {
    king[us] = m.from;
    if (m.flags & kCastle) {
      if (fileOf(m.to) == 6) {
        sq[m.to + 1] = sq[m.to - 1];
        sq[m.to - 1] = kEmpty;
      } else {
        sq[m.to - 2] = sq[m.to + 1];
        sq[m.to + 1] = kEmpty;
      }
    }
  }
  castle = u.castle;
  ep = u.ep;
  halfmove = u.halfmove;
  hash = u.hash;
}

// --- Évaluation -------------------------------------------------------------

static const int16_t kValue[7] = {0, 100, 320, 330, 500, 900, 0};

// Tables pièce-case vues des Blancs, ligne 0 = 8e rangée.
static const int8_t kPst[6][64] = {
    {0,  0,  0,  0,   0,   0,  0,  0,  50, 50, 50,  50, 50, 50,  50, 50, 10, 10, 20, 30, 30, 20,
     10, 10, 5,  5,  10,  25,  25, 10, 5,  5,  0,  0,   0,  20, 20, 0,   0,  0,  5,  -5, -10, 0,
     0,  -10, -5, 5,  5,  10, 10, -20, -20, 10, 10, 5,  0,  0,  0,  0,  0,  0,  0,  0},
    {-50, -40, -30, -30, -30, -30, -40, -50, -40, -20, 0,   0,   0,   0,   -20, -40, -30, 0,   10,  15,  15, 10,
     0,   -30, -30, 5,   15,  20,  20,  15,  5,   -30, -30, 0,   15,  20,  20,  15,  0,   -30, -30, 5,   10,  15,
     15,  10,  5,   -30, -40, -20, 0,   5,   5,   0,   -20, -40, -50, -40, -30, -30, -30, -30, -40, -50},
    {-20, -10, -10, -10, -10, -10, -10, -20, -10, 0,   0,   0,   0,   0,   0,   -10, -10, 0,   5,   10,  10, 5,
     0,   -10, -10, 5,   5,   10,  10,  5,   5,   -10, -10, 0,   10,  10,  10,  10,  0,   -10, -10, 10,  10,  10,
     10,  10,  10,  -10, -10, 5,   0,   0,   0,   0,   5,   -10, -20, -10, -10, -10, -10, -10, -10, -20},
    {0,  0, 0, 0, 0, 0, 0, 0, 5,  10, 10, 10, 10, 10, 10, 5,  -5, 0, 0, 0, 0, 0,
     0,  -5, -5, 0, 0, 0, 0, 0, 0,  -5, -5, 0, 0, 0, 0, 0, 0, -5, -5, 0, 0, 0,
     0,  0, 0, -5, -5, 0, 0, 0, 0, 0, 0,  -5, 0,  0,  0,  5,  5,  0,  0,  0},
    {-20, -10, -10, -5, -5, -10, -10, -20, -10, 0,  0,  0,  0,  0,  0,  -10, -10, 0,   5,   5,  5,   5,
     0,   -10, -5,  0,  5,  5,   5,   5,   0,   -5, 0,  0,  5,  5,  5,  5,   0,   -5,  -10, 5,  5,   5,
     5,   5,   0,   -10, -10, 0, 5,   0,   0,   0,   0,   -10, -20, -10, -10, -5, -5, -10, -10, -20},
    {-30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40,
     -40, -30, -30, -40, -40, -50, -50, -40, -40, -30, -20, -30, -30, -40, -40, -30, -30, -20, -10, -20, -20, -20,
     -20, -20, -20, -10, 20,  20,  0,   0,   0,   0,   20,  20,  20,  30,  10,  0,   0,   10,  30,  20},
};
static const int8_t kKingEnd[64] = {
    -50, -40, -30, -20, -20, -30, -40, -50, -30, -20, -10, 0,   0,   -10, -20, -30, -30, -10, 20,  30,  30,  20,
    -10, -30, -30, -10, 30,  40,  40,  30,  -10, -30, -30, -10, 30,  40,  40,  30,  -10, -30, -30, -10, 20,  30,
    30,  20,  -10, -30, -30, -30, 0,   0,   0,   0,   -30, -30, -50, -30, -30, -30, -30, -30, -30, -50};
static const int8_t kPassed[8] = {0, 5, 10, 20, 35, 60, 100, 0};

static inline int pstIndex(int s, int color) {
  return color == 0 ? (7 - rankOf(s)) * 8 + fileOf(s) : rankOf(s) * 8 + fileOf(s);
}

int Position::evaluate() const {
  // Pions par colonne (indices 1..8, 0 et 9 = bords) : rangées extrêmes.
  int8_t minR[2][10], maxR[2][10], count[2][10];
  for (int c = 0; c < 2; c++) {
    for (int f = 0; f < 10; f++) {
      minR[c][f] = 8;
      maxR[c][f] = -1;
      count[c][f] = 0;
    }
  }
  int phase = 0, bishops[2] = {0, 0}, nonPawn[2] = {0, 0}, pawns[2] = {0, 0};
  for (int s = 0; s < 128; s++) {
    if (off(s)) {
      s += 7;
      continue;
    }
    uint8_t p = sq[s];
    if (!p) continue;
    int c = colorOf(p), t = typeOf(p);
    if (t == kPawn) {
      int f = fileOf(s) + 1, r = rankOf(s);
      count[c][f]++;
      pawns[c]++;
      if (r < minR[c][f]) minR[c][f] = (int8_t)r;
      if (r > maxR[c][f]) maxR[c][f] = (int8_t)r;
    } else if (t != kKing) {
      static const int kPhase[7] = {0, 0, 1, 1, 2, 4, 0};
      phase += kPhase[t];
      nonPawn[c] += kValue[t];
      if (t == kBishop) bishops[c]++;
    }
  }
  if (phase > 24) phase = 24;

  int score[2] = {0, 0};
  for (int s = 0; s < 128; s++) {
    if (off(s)) {
      s += 7;
      continue;
    }
    uint8_t p = sq[s];
    if (!p) continue;
    int c = colorOf(p), t = typeOf(p), them = c ^ 1;
    int idx = pstIndex(s, c);
    int v = kValue[t];
    if (t == kKing) {
      v += (kPst[5][idx] * phase + kKingEnd[idx] * (24 - phase)) / 24;
    } else {
      v += kPst[t - 1][idx];
    }
    int f = fileOf(s) + 1, r = rankOf(s);
    if (t == kPawn) {
      bool passed;
      if (c == 0) {
        passed = maxR[1][f - 1] <= r && maxR[1][f] <= r && maxR[1][f + 1] <= r;
      } else {
        passed = minR[0][f - 1] >= r && minR[0][f] >= r && minR[0][f + 1] >= r;
      }
      if (passed) {
        int adv = c == 0 ? r : 7 - r;
        v += kPassed[adv] * (48 - phase) / 32;
      }
      if (count[c][f - 1] == 0 && count[c][f + 1] == 0) v -= 12;  // isolé
    } else if (t == kRook) {
      if (count[c][f] == 0) v += count[them][f] == 0 ? 15 : 8;  // colonne ouverte / semi-ouverte
    }
    score[c] += v;
  }
  for (int c = 0; c < 2; c++) {
    for (int f = 1; f <= 8; f++) {
      if (count[c][f] > 1) score[c] -= 14 * (count[c][f] - 1);  // pions doublés
    }
    if (bishops[c] >= 2) score[c] += 30;
  }

  // Finale gagnante sans pions adverses : repousser le roi adverse au bord
  // et en rapprocher le sien (aide à mater à faible profondeur).
  for (int c = 0; c < 2; c++) {
    int them = c ^ 1;
    if (pawns[them] == 0 && nonPawn[c] - nonPawn[them] >= 400 && phase <= 10) {
      int k = king[them], kf = fileOf(k), kr = rankOf(k);
      int edge = maxInt(3 - kf, kf - 4) + maxInt(3 - kr, kr - 4);
      int dist = absInt(fileOf(king[c]) - kf) + absInt(rankOf(king[c]) - kr);
      score[c] += edge * 12 + (14 - dist) * 5;
    }
  }
  int total = score[0] - score[1];
  return (side == 0 ? total : -total) + 10;  // + trait
}

int Position::material(int s) const {
  int m = 0;
  for (int i = 0; i < 128; i++) {
    if (!off(i) && sq[i] && colorOf(sq[i]) == s) m += kValue[typeOf(sq[i])];
  }
  return m;
}

bool Position::insufficientMaterial() const {
  int minors = 0, bishopColors = 0, knights = 0;
  for (int s = 0; s < 128; s++) {
    if (off(s)) {
      s += 7;
      continue;
    }
    int t = typeOf(sq[s]);
    if (t == kPawn || t == kRook || t == kQueen) return false;
    if (t == kKnight) {
      knights++;
      minors++;
    }
    if (t == kBishop) {
      minors++;
      bishopColors |= 1 << ((fileOf(s) + rankOf(s)) & 1);
    }
  }
  if (minors <= 1) return true;
  // Seulement des fous, tous sur des cases de même couleur.
  return knights == 0 && bishopColors != 3;
}

// --- Partie -----------------------------------------------------------------

void Game::reset() {
  m_pos.reset();
  m_count = 0;
}

Move Game::find(int from, int to, int promo) const {
  Move list[256];
  int n = m_pos.legalMoves(list);
  for (int i = 0; i < n; i++) {
    if (list[i].from == from && list[i].to == to) {
      if (!(list[i].flags & kPromotion) || list[i].promo == promo || (promo == 0 && list[i].promo == kQueen)) {
        return list[i];
      }
    }
  }
  return Move();
}

bool Game::play(const Move& m) {
  if (m_count >= kMaxMoves) return false;
  Move legal = find(m.from, m.to, m.promo);
  if (!legal.valid()) return false;
  if (!m_pos.make(legal, m_undo[m_count])) return false;
  m_moves[m_count++] = legal;
  return true;
}

bool Game::undo() {
  if (m_count == 0) return false;
  m_count--;
  m_pos.unmake(m_moves[m_count], m_undo[m_count]);
  return true;
}

int Game::repetitions() const {
  int n = 1;
  int stop = m_count - m_pos.halfmove;
  if (stop < 0) stop = 0;
  for (int i = m_count - 2; i >= stop; i -= 2) {
    if (m_undo[i].hash == m_pos.hash) n++;
  }
  return n;
}

Result Game::status() const {
  Move list[256];
  if (m_pos.legalMoves(list) == 0) return m_pos.inCheck() ? Result::Checkmate : Result::Stalemate;
  if (m_pos.halfmove >= 100) return Result::FiftyMoves;
  if (repetitions() >= 3) return Result::Repetition;
  if (m_pos.insufficientMaterial()) return Result::Material;
  if (full()) return Result::TooLong;
  return Result::Ongoing;
}

int Game::captured(int s, uint8_t* out) const {
  int n = 0;
  for (int i = s; i < m_count; i += 2) {
    if (m_undo[i].captured) out[n++] = (uint8_t)typeOf(m_undo[i].captured);
  }
  // Tri décroissant (insertion, au plus 16 éléments).
  for (int i = 1; i < n; i++) {
    uint8_t v = out[i];
    int j = i - 1;
    while (j >= 0 && out[j] < v) {
      out[j + 1] = out[j];
      j--;
    }
    out[j + 1] = v;
  }
  return n;
}

// --- Notation -----------------------------------------------------------------

void squareName(int s, char* out) {
  out[0] = (char)('a' + fileOf(s));
  out[1] = (char)('1' + rankOf(s));
  out[2] = 0;
}

void toSan(const Position& before, const Move& m, char* out) {
  static const char kLetter[7] = {' ', 'P', 'C', 'F', 'T', 'D', 'R'};
  char* q = out;
  int t = typeOf(before.sq[m.from]);
  if (m.flags & kCastle) {
    const char* s = fileOf(m.to) == 6 ? "O-O" : "O-O-O";
    while (*s) *q++ = *s++;
  } else {
    if (t == kPawn) {
      if (m.flags & kCapture) *q++ = (char)('a' + fileOf(m.from));
    } else {
      *q++ = kLetter[t];
      Move list[256];
      int n = before.legalMoves(list);
      bool ambiguous = false, sameFile = false, sameRank = false;
      for (int i = 0; i < n; i++) {
        const Move& o = list[i];
        if (o.to != m.to || o.from == m.from || typeOf(before.sq[o.from]) != t) continue;
        ambiguous = true;
        if (fileOf(o.from) == fileOf(m.from)) sameFile = true;
        if (rankOf(o.from) == rankOf(m.from)) sameRank = true;
      }
      if (ambiguous) {
        if (!sameFile) {
          *q++ = (char)('a' + fileOf(m.from));
        } else if (!sameRank) {
          *q++ = (char)('1' + rankOf(m.from));
        } else {
          *q++ = (char)('a' + fileOf(m.from));
          *q++ = (char)('1' + rankOf(m.from));
        }
      }
    }
    if (m.flags & kCapture) *q++ = 'x';
    *q++ = (char)('a' + fileOf(m.to));
    *q++ = (char)('1' + rankOf(m.to));
    if (m.flags & kPromotion) {
      *q++ = '=';
      *q++ = kLetter[m.promo];
    }
  }
  Position after = before;
  Undo u;
  if (after.make(m, u) && after.inCheck()) {
    Move list[256];
    *q++ = after.legalMoves(list) == 0 ? '#' : '+';
  }
  *q = 0;
}

// --- Bot ----------------------------------------------------------------------

static constexpr int kMate = 30000;
static constexpr int kMateBound = 29000;
static constexpr int kInf = 32000;

Search::Limits Search::level(int lv) {
  static const Limits kLevels[10] = {
      {1, 400, 360}, {1, 500, 190}, {2, 700, 110}, {2, 800, 45},   {3, 1000, 22},
      {4, 1500, 6},  {5, 2500, 0},  {6, 4000, 0},  {7, 6500, 0},   {12, 10000, 0},
  };
  if (lv < 0) lv = 0;
  if (lv > 9) lv = 9;
  return kLevels[lv];
}

uint32_t Search::rand() {
  m_seed ^= m_seed << 13;
  m_seed ^= m_seed >> 17;
  m_seed ^= m_seed << 5;
  return m_seed;
}

void Search::start(const Game& game, const Limits& limits, uint32_t nowMs, uint32_t seed) {
  m_game = &game;
  m_pos = game.pos();
  m_limits = limits;
  // Un peu de variété dans les ouvertures, même aux niveaux forts.
  if (m_limits.noise < 10 && game.count() < 8) m_limits.noise = 10;
  m_startMs = nowMs;
  m_seed = seed | 1;
  m_sp = 0;
  m_top = 0;
  m_depth = m_depthDone = 0;
  m_nodes = 0;
  m_score = 0;
  m_best = m_rootBest = Move();
  for (int i = 0; i < kMaxPly; i++) m_killers[i][0] = m_killers[i][1] = Move();
  Move list[256];
  int n = m_pos.legalMoves(list);
  m_running = n > 0;
  m_single = n == 1;
  if (n > 0) m_best = list[rand() % (uint32_t)n];  // filet de sécurité
  if (m_single) m_best = list[0];
}

void Search::push(int depth, int alpha, int beta) {
  Frame& f = m_frames[m_sp++];
  f.alpha = (int16_t)alpha;
  f.beta = (int16_t)beta;
  f.best = (int16_t)-kInf;
  f.depth = (int8_t)depth;
  f.stage = 0;
  f.first = f.end = f.next = (uint16_t)m_top;
  f.legal = 0;
  f.inCheck = f.quiet = false;
  f.bestMove = Move();
}

bool Search::repeated() const {
  int ply = m_sp - 1;
  int window = m_pos.halfmove;
  // Positions de la recherche (même camp au trait : un coup sur deux).
  for (int k = ply - 2; k >= 0 && ply - k <= window; k -= 2) {
    if (m_path[k] == m_pos.hash) return true;
  }
  // Puis celles de la partie.
  int back = ply;  // demi-coups déjà remontés
  for (int i = m_game->count() - 1; i >= 0 && back < window; i--) {
    back++;
    if (((back) & 1) == 0 && m_game->hashBefore(i) == m_pos.hash) return true;
  }
  return false;
}

int Search::scoreMove(const Move& m, int ply) const {
  if (ply == 0 && m == m_rootBest) return 30000;
  if (m.flags & kCapture) {
    int victim = (m.flags & kEnPassant) ? kPawn : typeOf(m_pos.sq[m.to]);
    return 10000 + victim * 16 - typeOf(m_pos.sq[m.from]);
  }
  if (m.flags & kPromotion) return 9000 + m.promo;
  if (m == m_killers[ply][0]) return 8000;
  if (m == m_killers[ply][1]) return 7900;
  return 0;
}

void Search::enter(Frame& f) {
  m_nodes++;
  int ply = m_sp - 1;
  if (ply > 0 && (m_pos.halfmove >= 100 || repeated())) {
    ret(0);
    return;
  }
  if (ply >= kMaxPly - 2 || m_top + 256 > kMoveBuffer) {
    ret(m_pos.evaluate());
    return;
  }
  f.inCheck = m_pos.inCheck();
  if (f.inCheck && ply > 0 && ply < kMaxPly - 12) f.depth++;  // extension d'échec
  f.quiet = f.depth <= 0;
  if (f.quiet) {
    int stand = m_pos.evaluate();
    if (stand >= f.beta) {
      ret(stand);
      return;
    }
    if (stand > f.alpha) f.alpha = (int16_t)stand;
    f.best = (int16_t)stand;
  } else {
    f.best = (int16_t)(-kMate + ply);
  }
  int n = m_pos.generate(m_moves + m_top, f.quiet);
  f.first = f.next = (uint16_t)m_top;
  f.end = (uint16_t)(m_top + n);
  m_top += n;
  for (int i = f.first; i < f.end; i++) m_scores[i] = (int16_t)scoreMove(m_moves[i], ply);
  f.stage = 1;
}

void Search::advance(Frame& f) {
  int ply = m_sp - 1;
  while (f.next < f.end) {
    int bi = f.next;
    for (int i = f.next + 1; i < f.end; i++) {
      if (m_scores[i] > m_scores[bi]) bi = i;
    }
    if (bi != f.next) {
      Move tm = m_moves[bi];
      m_moves[bi] = m_moves[f.next];
      m_moves[f.next] = tm;
      int16_t ts = m_scores[bi];
      m_scores[bi] = m_scores[f.next];
      m_scores[f.next] = ts;
    }
    Move m = m_moves[f.next++];
    m_path[ply] = m_pos.hash;
    if (!m_pos.make(m, f.undo)) continue;
    f.legal++;
    f.current = m;
    push(f.depth - 1, -f.beta, -f.alpha);
    return;
  }
  int v = f.best;
  if (f.legal == 0 && !f.quiet) v = f.inCheck ? -kMate + ply : 0;
  ret(v);
}

void Search::ret(int value) {
  while (true) {
    Frame& f = m_frames[--m_sp];
    m_top = f.first;
    if (m_sp == 0) {
      if (f.bestMove.valid()) {
        m_best = m_rootBest = f.bestMove;
        m_score = value;
      }
      m_depthDone = m_depth;
      return;
    }
    Frame& p = m_frames[m_sp - 1];
    m_pos.unmake(p.current, p.undo);
    int v = -value;
    if (m_sp == 1 && m_limits.noise > 0 && v > -kMateBound && v < kMateBound) {
      v += (int)(rand() % (uint32_t)(m_limits.noise + 1)) - m_limits.noise / 2;
    }
    if (v > p.best) {
      p.best = (int16_t)v;
      p.bestMove = p.current;
    }
    if (v > p.alpha) p.alpha = (int16_t)v;
    if (p.alpha >= p.beta) {
      int ply = m_sp - 1;
      if (!(p.current.flags & (kCapture | kPromotion)) && !(p.current == m_killers[ply][0])) {
        m_killers[ply][1] = m_killers[ply][0];
        m_killers[ply][0] = p.current;
      }
      value = p.best;
      continue;  // coupure : ce nœud renvoie à son tour
    }
    return;
  }
}

bool Search::step(uint32_t nowMs, uint32_t nodeBudget) {
  if (!m_running) return true;
  if (m_single) {
    m_running = false;
    return true;
  }
  if (m_depthDone >= 1 && nowMs - m_startMs >= m_limits.timeMs) {
    // Temps écoulé : le meilleur coup de l'itération en cours s'il y en a un
    // d'examiné entièrement, sinon celui de l'itération précédente.
    if (m_sp > 0 && m_frames[0].bestMove.valid()) m_best = m_frames[0].bestMove;
    m_sp = 0;
    m_running = false;
    return true;
  }
  uint32_t stopAt = m_nodes + nodeBudget;
  while (true) {
    if (m_nodes >= stopAt) return false;
    if (m_sp == 0) {
      bool mateFound = m_depthDone > 0 && (m_score > kMateBound || m_score < -kMateBound);
      if (m_depth >= m_limits.depth || mateFound) {
        m_running = false;
        return true;
      }
      m_depth++;
      push(m_depth, -kInf, kInf);
    }
    Frame& f = m_frames[m_sp - 1];
    if (f.stage == 0) {
      enter(f);
    } else {
      advance(f);
    }
  }
}

}  // namespace lw::chess
