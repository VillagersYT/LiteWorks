#pragma once

#include <stdint.h>

// Moteur d'échecs autonome (aucune dépendance) : règles complètes (roque,
// prise en passant, promotion, échec et mat, pat, répétition, 50 coups,
// matériel insuffisant), notation algébrique française, et un bot à
// recherche alpha-bêta découpée en tranches (pile explicite, sans
// récursion) : l'interface reste fluide pendant qu'il réfléchit.
namespace lw::chess {

// Pièces : type (1..6) | couleur (0 Blancs, 8 Noirs). Cases en 0x88 :
// rang * 16 + colonne (a1 = 0, h8 = 0x77).
enum : uint8_t { kEmpty = 0, kPawn = 1, kKnight = 2, kBishop = 3, kRook = 4, kQueen = 5, kKing = 6 };
constexpr uint8_t kBlackBit = 8;
constexpr uint8_t kNoSquare = 0x80;

inline int typeOf(uint8_t p) { return p & 7; }
inline int colorOf(uint8_t p) { return p >> 3; }
inline int fileOf(int sq) { return sq & 7; }
inline int rankOf(int sq) { return sq >> 4; }
inline int square(int file, int rank) { return rank * 16 + file; }

enum MoveFlags : uint8_t {
  kCapture = 1,
  kEnPassant = 2,
  kCastle = 4,
  kDoublePush = 8,
  kPromotion = 16,
};

struct Move {
  uint8_t from = 0, to = 0, promo = 0, flags = 0;
  bool operator==(const Move& o) const { return from == o.from && to == o.to && promo == o.promo; }
  bool valid() const { return from != to; }
  // Forme compacte (sauvegarde) : de 0..63, vers 0..63, promotion 0..3.
  uint16_t pack() const;
  static Move unpack(uint16_t v);
};

struct Undo {
  uint8_t captured, castle, ep, halfmove;
  uint32_t hash;
};

// Une position, avec coup / annulation.
struct Position {
  uint8_t sq[128];
  uint8_t side;    // 0 Blancs, 1 Noirs au trait
  uint8_t castle;  // 1 petit roque blanc, 2 grand blanc, 4 petit noir, 8 grand noir
  uint8_t ep;      // case de prise en passant, kNoSquare sinon
  uint8_t halfmove;
  uint8_t king[2];
  uint32_t hash;

  void reset();  // position initiale
  void computeHash();
  bool attacked(int s, int bySide) const;
  bool inCheck() const { return attacked(king[side], side ^ 1); }
  // Coups pseudo-légaux. capturesOnly : prises et promotions en dame.
  int generate(Move* out, bool capturesOnly) const;
  int legalMoves(Move* out) const;  // out : au moins 256 places
  // Joue le coup ; false (position inchangée) s'il laisse le roi en échec.
  bool make(const Move& m, Undo& u);
  void unmake(const Move& m, const Undo& u);
  int evaluate() const;  // centipions, du point de vue du camp au trait
  bool insufficientMaterial() const;
  int material(int side) const;  // sans les rois
};

enum class Result : uint8_t {
  Ongoing,
  Checkmate,      // le camp au trait est mat
  Stalemate,
  Repetition,
  FiftyMoves,
  Material,
  Timeout,        // le camp au trait n'a plus de temps
  TimeoutDraw,    // temps écoulé mais l'adversaire ne peut pas mater
  Resigned,       // le camp au trait abandonne
  DrawAgreed,
  TooLong,
};

// Partie : position courante + historique (annulation, répétitions).
class Game {
 public:
  static constexpr int kMaxMoves = 400;  // demi-coups

  void reset();
  const Position& pos() const { return m_pos; }
  int count() const { return m_count; }
  const Move& move(int i) const { return m_moves[i]; }
  bool full() const { return m_count >= kMaxMoves; }
  // Coup légal (vérifié) : false sinon.
  bool play(const Move& m);
  bool undo();
  int repetitions() const;  // occurrences de la position courante (elle comprise)
  // Hash des positions passées : pour la détection de répétition du bot.
  uint32_t hashBefore(int i) const { return m_undo[i].hash; }
  Result status() const;  // fin de partie « par les règles » (mat, pat...)
  // Le coup légal correspondant (de, vers, promotion) ; invalide sinon.
  Move find(int from, int to, int promo) const;
  // Pièces prises par `side` (types, du plus fort au plus faible).
  int captured(int side, uint8_t* out) const;

 private:
  Position m_pos;
  Move m_moves[kMaxMoves];
  Undo m_undo[kMaxMoves];
  int m_count = 0;
};

// Notation algébrique française (R D T F C) : « Cf3 », « exd5 », « O-O »,
// « e8=D+ ». `before` : position avant le coup. out : 10 caractères.
void toSan(const Position& before, const Move& m, char* out);
// Nom d'une case : « e4 ».
void squareName(int sq, char* out);

// Bot : recherche alpha-bêta itérative en profondeur (tables pièce-case,
// quiescence, coups tueurs, extension d'échec), exécutée par tranches.
class Search {
 public:
  struct Limits {
    int depth;        // profondeur maximale
    uint32_t timeMs;  // temps de réflexion maximal
    int noise;        // aléa ajouté aux scores à la racine (niveaux faibles)
  };
  // Paramètres d'un niveau 0..9.
  static Limits level(int level);

  void start(const Game& game, const Limits& limits, uint32_t nowMs, uint32_t seed);
  // Avance la recherche d'au plus `nodeBudget` nœuds. nowMs : heure
  // actuelle (limite de temps totale). true : terminé.
  bool step(uint32_t nowMs, uint32_t nodeBudget);
  void stop() { m_running = false; }
  bool running() const { return m_running; }
  Move best() const { return m_best; }
  int score() const { return m_score; }  // du point de vue du camp qui joue
  int depth() const { return m_depthDone; }
  uint32_t nodes() const { return m_nodes; }

 private:
  static constexpr int kMaxPly = 40;
  static constexpr int kMoveBuffer = 900;

  struct Frame {
    int16_t alpha, beta, best;
    int8_t depth;
    uint8_t stage;  // 0 entrée, 1 boucle
    uint16_t first, end, next;
    uint8_t legal;
    bool inCheck, quiet;  // quiet : quiescence
    Move bestMove, current;
    Undo undo;
  };

  void push(int depth, int alpha, int beta);
  void enter(Frame& f);
  void advance(Frame& f);
  void ret(int value);
  bool repeated() const;
  int scoreMove(const Move& m, int ply) const;
  uint32_t rand();

  const Game* m_game = nullptr;
  Position m_pos;
  Limits m_limits{};
  Frame m_frames[kMaxPly];
  int m_sp = 0;
  Move m_moves[kMoveBuffer];
  int16_t m_scores[kMoveBuffer];
  int m_top = 0;
  Move m_killers[kMaxPly][2];
  uint32_t m_path[kMaxPly];  // hash avant chaque coup de la recherche
  Move m_best, m_rootBest;
  int m_score = 0;
  int m_depth = 0, m_depthDone = 0;
  uint32_t m_nodes = 0;
  uint32_t m_startMs = 0;
  uint32_t m_seed = 1;
  bool m_running = false;
  bool m_single = false;
};

}  // namespace lw::chess
