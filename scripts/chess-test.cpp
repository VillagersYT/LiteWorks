// Tests du moteur d'échecs (src/games/chess.*) sur PC : perft (génération
// des coups), règles de fin de partie, notation, et parties bot contre bot.
// Lancé par scripts/chess-test.sh.
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "games/chess.h"

using namespace lw::chess;

static int g_failures = 0;
static void check(bool ok, const char* what) {
  if (!ok) {
    printf("ÉCHEC : %s\n", what);
    g_failures++;
  }
}

// Position depuis une FEN (tests seulement).
static void loadFen(Position& p, const char* fen) {
  for (int i = 0; i < 128; i++) p.sq[i] = 0;
  int rank = 7, file = 0;
  const char* s = fen;
  for (; *s && *s != ' '; s++) {
    char c = *s;
    if (c == '/') {
      rank--;
      file = 0;
    } else if (c >= '1' && c <= '8') {
      file += c - '0';
    } else {
      const char* kinds = "pnbrqk";
      bool black = c >= 'a';
      char lower = black ? c : (char)(c + 32);
      int t = (int)(strchr(kinds, lower) - kinds) + 1;
      p.sq[square(file, rank)] = (uint8_t)(t | (black ? kBlackBit : 0));
      if (t == kKing) p.king[black ? 1 : 0] = (uint8_t)square(file, rank);
      file++;
    }
  }
  s++;
  p.side = *s == 'b' ? 1 : 0;
  s += 2;
  p.castle = 0;
  for (; *s && *s != ' '; s++) {
    if (*s == 'K') p.castle |= 1;
    if (*s == 'Q') p.castle |= 2;
    if (*s == 'k') p.castle |= 4;
    if (*s == 'q') p.castle |= 8;
  }
  s++;
  p.ep = kNoSquare;
  if (*s && *s != '-') p.ep = (uint8_t)square(s[0] - 'a', s[1] - '1');
  p.halfmove = 0;
  p.computeHash();
}

static uint64_t perft(Position& p, int depth) {
  Move list[256];
  int n = p.generate(list, false);
  uint64_t total = 0;
  for (int i = 0; i < n; i++) {
    Undo u;
    uint32_t before = p.hash;
    if (!p.make(list[i], u)) continue;
    // Hash incrémental = hash recalculé ?
    uint32_t inc = p.hash;
    p.computeHash();
    if (inc != p.hash) {
      // L'ep n'est posée que si une prise est possible : même règle des deux côtés.
      static bool reported = false;
      if (!reported) printf("ÉCHEC : hash incrémental différent\n"), g_failures++, reported = true;
    }
    total += depth <= 1 ? 1 : perft(p, depth - 1);
    p.unmake(list[i], u);
    if (p.hash != before) {
      static bool reported2 = false;
      if (!reported2) printf("ÉCHEC : hash non restauré\n"), g_failures++, reported2 = true;
    }
  }
  return total;
}

static void perftCase(const char* fen, int depth, uint64_t expected) {
  Position p;
  loadFen(p, fen);
  uint8_t snapshot[128];
  memcpy(snapshot, p.sq, 128);
  uint64_t n = perft(p, depth);
  char what[200];
  snprintf(what, sizeof what, "perft(%d) %s = %llu (attendu %llu)", depth, fen, (unsigned long long)n,
           (unsigned long long)expected);
  check(n == expected, what);
  check(memcmp(snapshot, p.sq, 128) == 0, "plateau restauré après perft");
  printf("  perft %d = %llu %s\n", depth, (unsigned long long)n, n == expected ? "ok" : "FAUX");
}


static Move bestMove(Game& g, int level, int* depthOut = nullptr) {
  static Search s;
  Search::Limits l = Search::level(level);
  l.timeMs = 1u << 30;  // profondeur fixe, reproductible
  s.start(g, l, 0, 1234);
  while (!s.step(0, 1u << 30)) {
  }
  if (depthOut) *depthOut = s.depth();
  return s.best();
}

static bool playSan(Game& g, const char* san) {
  Move list[256];
  int n = g.pos().legalMoves(list);
  for (int i = 0; i < n; i++) {
    char buf[12];
    toSan(g.pos(), list[i], buf);
    if (strcmp(buf, san) == 0) return g.play(list[i]);
  }
  return false;
}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  printf("== Perft\n");
  const char* start = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq -";
  perftCase(start, 1, 20);
  perftCase(start, 2, 400);
  perftCase(start, 3, 8902);
  perftCase(start, 4, 197281);
  const char* kiwi = "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -";
  perftCase(kiwi, 1, 48);
  perftCase(kiwi, 2, 2039);
  perftCase(kiwi, 3, 97862);
  perftCase(kiwi, 4, 4085603);
  const char* p3 = "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - -";
  perftCase(p3, 4, 43238);
  perftCase(p3, 5, 674624);
  const char* p4 = "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq -";
  perftCase(p4, 3, 9467);
  perftCase(p4, 4, 422333);
  const char* p5 = "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ -";
  perftCase(p5, 3, 62379);

  printf("== Règles\n");
  {
    Game g;
    g.reset();
    check(playSan(g, "f3") && playSan(g, "e5") && playSan(g, "g4"), "coups du mat du berger inversé");
    check(playSan(g, "Dh4#"), "notation du mat « Dh4# »");
    check(g.status() == Result::Checkmate, "mat du lion détecté");
  }
  {
    Game g;
    g.reset();
    const char* moves[] = {"Cf3", "Cf6", "Cg1", "Cg8", "Cf3", "Cf6", "Cg1", "Cg8"};
    for (const char* m : moves) check(playSan(g, m), m);
    check(g.repetitions() == 3, "triple répétition comptée");
    check(g.status() == Result::Repetition, "triple répétition détectée");
    check(g.undo() && g.status() == Result::Ongoing, "annulation : partie en cours");
  }
  {
    Game g;
    g.reset();
    const char* moves[] = {"e4", "d5", "exd5", "c5", "dxc6", "Cf6", "cxb7", "Cc6", "bxa8=D"};
    for (const char* m : moves) check(playSan(g, m), m);
    uint8_t caps[16];
    check(g.captured(0, caps) == 4 && caps[0] == kRook, "pièces prises par les Blancs");
  }
  {
    Game g;
    g.reset();
    const char* moves[] = {"e4", "e5", "Cf3", "Cc6", "Fc4", "Fc5", "O-O"};
    for (const char* m : moves) check(playSan(g, m), m);
    check(g.pos().sq[square(5, 0)] == kRook && g.pos().king[0] == square(6, 0), "petit roque");
    char buf[12];
    Move m = g.find(square(4, 7), square(4, 6), 0);
    toSan(g.pos(), m, buf);
    check(strcmp(buf, "Re7") == 0, "notation « Re7 »");
  }
  {
    Position p;
    loadFen(p, "7k/5Q2/6K1/8/8/8/8/8 b - -");
    Move list[256];
    check(p.legalMoves(list) == 0 && !p.inCheck(), "pat détecté");
    loadFen(p, "8/8/8/4k3/8/8/2B5/4K3 w - -");
    check(p.insufficientMaterial(), "roi + fou contre roi : nulle");
    loadFen(p, "8/8/8/4k3/8/8/2BN4/4K3 w - -");
    check(!p.insufficientMaterial(), "roi + fou + cavalier : pas nul");
  }
  {
    // Pack / unpack d'une promotion.
    Move m;
    m.from = square(0, 6);
    m.to = square(0, 7);
    m.promo = kKnight;
    Move u = Move::unpack(m.pack());
    check(u.from == m.from && u.to == m.to && u.promo == kKnight, "pack/unpack promotion");
  }

  printf("== Tactique\n");
  {
    Game g;
    g.reset();
    const char* moves[] = {"e4", "e5", "Fc4", "Cc6", "Dh5", "Cf6"};
    for (const char* m : moves) check(playSan(g, m), m);
    Move m = bestMove(g, 5);
    char buf[12];
    toSan(g.pos(), m, buf);
    printf("  coup du berger : %s\n", buf);
    check(strcmp(buf, "Dxf7#") == 0, "le bot trouve Dxf7#");
  }

  printf("== Parties bot contre bot\n");
  int results[16] = {};
  clock_t t0 = clock();
  uint32_t totalNodes = 0;
  for (int gameIndex = 0; gameIndex < 6; gameIndex++) {
    Game g;
    g.reset();
    Search s;
    int lw = gameIndex % 3 + 3, lb = (gameIndex + 1) % 3 + 2;
    Result r = Result::Ongoing;
    while ((r = g.status()) == Result::Ongoing) {
      Search::Limits l = Search::level(g.pos().side == 0 ? lw : lb);
      l.timeMs = 1u << 30;
      s.start(g, l, 0, 77u + (uint32_t)g.count() * 31u + (uint32_t)gameIndex);
      while (!s.step(0, 1u << 30)) {
      }
      totalNodes += s.nodes();
      if (!g.play(s.best())) {
        check(false, "le bot a proposé un coup illégal");
        break;
      }
    }
    results[(int)r]++;
    printf("  partie %d (niv %d contre %d) : %d demi-coups, fin %d\n", gameIndex, lw, lb, g.count(), (int)r);
  }
  double secs = (double)(clock() - t0) / CLOCKS_PER_SEC;
  printf("  %u nœuds en %.2f s (%.0f k nœuds/s)\n", totalNodes, secs, totalNodes / secs / 1000.0);

  printf("== Profondeur 6 depuis la position initiale\n");
  {
    Game g;
    g.reset();
    Search s;
    Search::Limits l{6, 1u << 30, 0};
    s.start(g, l, 0, 5);
    clock_t c0 = clock();
    while (!s.step(0, 1u << 30)) {
    }
    printf("  %u nœuds en %.2f s\n", s.nodes(), (double)(clock() - c0) / CLOCKS_PER_SEC);
    check(s.nodes() < 2000000, "profondeur 6 : nombre de nœuds raisonnable");
  }

  printf(g_failures ? "\n%d échec(s)\n" : "\nTout est bon.\n", g_failures);
  return g_failures ? 1 : 0;
}
