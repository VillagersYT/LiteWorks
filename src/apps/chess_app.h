#pragma once

#include "apps/app.h"
#include "apps/arena_app.h"
#include "core/games_data.h"
#include "core/mathx.h"
#include "games/chess.h"
#include "ui/settings_list.h"

namespace lw {

// Échecs complets : contre l'ordi (10 niveaux), à deux sur la même
// calculatrice (plateau qui se retourne), ou ordi contre ordi. Pendule avec
// incrément, annulation, indices, promotion au choix, nulle proposée,
// abandon, partie en cours sauvegardée et reprise, statistiques par niveau.
//
// Vit dans la réserve commune des grosses apps (tuile ArenaApp, kTile) : si
// une autre la prend, l'app est reconstruite à la prochaine ouverture et
// reprend la partie sauvegardée (lwgames.sav, enregistrée à chaque coup, à
// chaque seconde de jeu et à l'ouverture du menu).
class ChessApp final : public App {
 public:
  static const ArenaApp::Info kTile;
  static void icon(Canvas& c, float cx, float cy, float size, uint8_t alpha);

  const char* name() const override { return kTile.name; }
  const char* description() const override { return kTile.description; }
  Color tint() const override { return toColor(kTile.tint); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override {
    icon(c, cx, cy, size, alpha);
  }
  const char* defaultFolder() const override { return kTile.folder; }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;
  // Partie en cours (y compris l'ordi qui réfléchit et le choix de promotion).
  bool playing() const override { return m_state == State::Playing || m_state == State::Promotion; }
  void pause() override;

 private:
  static constexpr int kCell = 26;
  static constexpr int kBoardX = 6, kBoardY = 6;
  static constexpr int kPanelX = 222, kPanelW = 92;
  static constexpr int kSanKeep = 18;
  static constexpr int kMenuItems = 24;

  enum class State : uint8_t { Menu, Playing, Promotion, Pause, Confirm, Over };
  enum class Ask : uint8_t { Resign, DrawOffer, NewGame };

  struct Slide {
    uint8_t piece;
    uint8_t from, to;
  };

  // Menu
  void buildMenu(bool keepCursor);
  void buildPause();
  void openMenu();

  // Partie
  void newGame();
  bool restoreSaved();
  void saveProgress();
  void playMove(const chess::Move& m);
  void afterMove();
  void endGame(chess::Result r, int winner);
  void undoMove();
  void requestHint();
  void offerDraw();
  void rebuildSan();
  bool isHuman(int side) const { return (m_human >> side) & 1; }
  bool humanTurn() const;
  bool animating() const { return m_animMs < m_animDur; }
  void selectSquare(int sq);
  void toast(const char* text);
  void updateBot(uint32_t dtMs);
  void startThinking(bool hint);
  bool cannotMate(int side) const;

  // Dessin
  void squareOrigin(int sq, float& x, float& y) const;
  void drawBoard(Canvas& c, const Palette& p) const;
  void drawPanel(Canvas& c, const Palette& p) const;
  void drawPlayerCard(Canvas& c, const Palette& p, int side, float y) const;
  void drawMoveList(Canvas& c, const Palette& p, float y, float h) const;
  void drawStatus(Canvas& c, const Palette& p) const;
  void drawPromotion(Canvas& c, const Palette& p) const;
  void drawCard(Canvas& c, const Palette& p, const char* title, const char* line1, const char* line2,
                float opacity) const;
  void drawMenuScreen(Canvas& c, const Palette& p) const;
  void boardColors(const Palette& p, Color& light, Color& dark) const;

  Shell* m_shell = nullptr;
  ChessPrefs* m_prefs = nullptr;
  ChessSaved* m_saved = nullptr;
  GameStats* m_stats = nullptr;

  SettingItem m_items[kMenuItems];
  SettingsList m_menu;
  SettingItem m_pauseItems[9];
  SettingsList m_pause;
  char m_statsText[40] = {};

  State m_state = State::Menu;
  float m_stateMs = 0;
  float m_time = 0;

  chess::Game m_game;
  chess::Search m_search;
  int m_human = 1;
  int m_levels[2] = {3, 3};
  int m_mode = 0;
  bool m_timed = false;
  int m_clockMs[2] = {0, 0};
  int m_incrementMs = 0;
  bool m_flipped = false;

  // Sélection et curseur
  int m_cursor = 0x14;  // e2
  Spring m_curX, m_curY;
  int m_selected = -1;
  uint8_t m_targets[32];
  int m_targetCount = 0;
  chess::Move m_last;
  chess::Move m_hint;
  chess::Result m_result = chess::Result::Ongoing;
  int m_winner = -1;
  bool m_inCheck = false;

  // Bot
  bool m_thinking = false;
  bool m_hintSearch = false;
  float m_thinkMs = 0;
  uint32_t m_nodeBudget = 1500;
  int m_lastScore = 0;  // dernier score du bot (de son point de vue)

  // Animation du dernier coup
  Slide m_slides[2];
  int m_slideCount = 0;
  uint8_t m_capturedPiece = 0;
  uint8_t m_capturedSq = 0;
  float m_animMs = 1, m_animDur = 1;

  // Promotion
  chess::Move m_promoMove;
  int m_promoChoice = 0;

  // Fenêtres
  Ask m_ask = Ask::Resign;
  int m_askChoice = 0;
  bool m_cardHidden = false;
  char m_toast[40] = {};
  float m_toastMs = 0;

  // Notation des derniers coups (anneau).
  char m_san[kSanKeep][10];
  int m_sanFirst = 0;  // numéro du demi-coup de m_san[0]
  int m_sanCount = 0;
};

}  // namespace lw
