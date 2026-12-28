#pragma once

#include <stdint.h>

#include "apps/app.h"
#include "apps/arena_app.h"
#include "core/mathx.h"
#include "core/package.h"

namespace lw {

// Fiches de révision : cartes question / réponse, écrites dans le Bloc-notes
// (note dont le titre commence par « # » ou contient « fiche ») ou sur le site
// LiteWorks (données externes, section FICH). Répétition espacée (boîtes de
// Leitner 1 à 5) : une carte ratée revient vite et souvent, une carte sue de
// plus en plus rarement. Progression enregistrée dans lwcards.sav.
// L'app vit dans la réserve commune (tuile ArenaApp).
class FlashcardsApp final : public App {
 public:
  static const ArenaApp::Info kTile;
  // Mémoire de la réserve non remise à zéro : marque « pas encore lue ».
  FlashcardsApp() { m_loaded = false; }
  static void icon(Canvas& c, float cx, float cy, float size, uint8_t alpha);

  const char* name() const override { return kTile.name; }
  const char* description() const override { return kTile.description; }
  Color tint() const override { return toColor(kTile.tint); }
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override {
    icon(c, cx, cy, size, alpha);
  }

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

  // Découpe d'une ligne de note en question / réponse (publique pour les tests).
  // Renvoie false si la ligne n'est pas une carte.
  static bool splitLine(const char* s, int n, int& qa, int& qn, int& aa, int& an);

 private:
  static constexpr int kMaxNotes = 40;
  static constexpr int kNotesSize = 8192;  // lwnotes.sav (format du Bloc-notes)
  static constexpr int kNotesCap = kNotesSize - 8 - 2 * kMaxNotes;
  static constexpr int kMaxDecks = 56;     // 40 notes + 16 paquets du site
  static constexpr int kMaxCards = 300;
  static constexpr int kProgressEntries = 510;
  static constexpr int kSessionMax = 20;

  struct NotesFile {
    char magic[4];
    uint16_t count;
    uint16_t total;
    uint16_t len[kMaxNotes];
    char text[kNotesCap];
  };
  static_assert(sizeof(NotesFile) == kNotesSize, "lwnotes.sav");

  // Progression : 28 bits d'empreinte de la carte, 4 bits de boîte (1 à 5).
  struct Progress {
    char magic[4];
    uint16_t count;
    uint16_t clock;
    uint32_t entries[kProgressEntries];
  };
  static_assert(sizeof(Progress) == 2048, "lwcards.sav");

  struct Deck {
    char name[32];
    uint8_t fromSite;  // 0 : note du Bloc-notes, 1 : paquet du site
    uint8_t index;     // note ou paquet
    uint16_t cards;
    uint16_t mastered;  // cartes en boîte 4 ou 5
    uint16_t seen;      // cartes déjà vues
    uint16_t score;     // somme des (boîte - 1) : 4 par carte maîtrisée
  };
  struct Card {
    const char* q;
    const char* a;
    uint16_t qn, an;
    uint32_t hash;
  };

  enum class Screen : uint8_t { List, Card, Summary };

  void load(Shell& shell);
  void buildDecks();
  int loadCards(int deck);  // remplit m_cards, renvoie leur nombre
  uint32_t cardHash(const Deck& d, const char* q, int qn) const;
  int boxOf(uint32_t hash) const;
  void setBox(uint32_t hash, int box);
  void countProgress(Deck& d);
  void saveProgress(Shell& shell);

  void startSession(int deck);
  int pickCard();
  void nextCard();
  void grade(Shell& shell, bool knew);

  void drawList(Canvas& c, const Palette& p) const;
  void drawEmpty(Canvas& c, const Palette& p, float intro) const;
  void drawCard(Canvas& c, const Palette& p) const;
  void drawSummary(Canvas& c, const Palette& p) const;

  bool m_loaded;
  const Package* m_shellPackage = nullptr;
  bool m_storageOk = false;
  Screen m_screen = Screen::List;
  float m_screenMs = 0, m_time = 0;

  NotesFile m_notes;
  Progress m_progress;
  bool m_progressDirty = false;
  Deck m_decks[kMaxDecks];
  int m_deckCount = 0;

  // Liste
  int m_sel = 0;
  Spring m_listScroll, m_listHl;

  // Session
  int m_deck = -1;
  Card m_cards[kMaxCards];
  int m_cardCount = 0;
  int m_card = -1;           // carte affichée
  int m_shown = 0, m_length = 0;
  int m_knew = 0, m_missed = 0;
  int m_recent[3] = {-1, -1, -1};
  int m_again = -1, m_againAt = 0;  // carte ratée à revoir bientôt
  bool m_flipped = false;
  Spring m_flip;             // 0 : question, 1 : réponse
  float m_outMs = -1;        // carte qui s'en va (>= 0), vers la droite si m_outKnew
  bool m_outKnew = false;
  float m_inMs = 0;          // carte qui arrive
  int m_prevBox = 0, m_newBox = 0;

  char m_toast[48] = {};
  float m_toastMs = 0;
};

}  // namespace lw
