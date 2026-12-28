#pragma once

#include <stdint.h>

#include "apps/app.h"
#include "apps/arena_app.h"
#include "core/mathx.h"

namespace lw {

// Bloc-notes : liste de notes (la plus récente en tête), éditeur de texte
// multiligne avec retour à la ligne automatique, saisie au clavier de la
// calculatrice (lettres comme en mode Alpha, majuscules, chiffres et
// symboles), palette d'accents et de symboles (Boîte à outils).
// Les notes sont enregistrées dans l'espace de fichiers (lwnotes.sav, taille
// fixe), à chaque pause dans la frappe et en quittant une note. L'app vit
// dans la réserve commune (tuile ArenaApp) : relue à chaque reconstruction.
class NotesApp final : public App {
 public:
  static const ArenaApp::Info kTile;
  // Construite dans la réserve commune (mémoire non remise à zéro) : marque
  // « pas encore lue », pour relire les notes à la première ouverture.
  NotesApp() { m_file.magic[0] = 0; }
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
  bool usesXnt() const override { return m_screen == Screen::Edit; }

 private:
  static constexpr int kMaxNotes = 40;
  static constexpr int kRecordSize = 8192;  // lwnotes.sav
  static constexpr int kCap = kRecordSize - 8 - 2 * kMaxNotes;  // octets de texte, toutes notes
  static constexpr int kCols = 50;         // caractères par ligne affichée
  static constexpr int kMaxLines = 800;
  static constexpr int kLineH = 12, kTextTop = 30, kTextBottom = 210;
  static constexpr int kVisibleLines = (kTextBottom - kTextTop) / kLineH;
  static constexpr int kPaletteCols = 10;
  static constexpr int kMaxPalette = 60;

  enum class Screen : uint8_t { List, Edit };
  enum class Mode : uint8_t { Lower, Upper, Digits };

  // Données
  int offsetOf(int note) const;
  void load(Shell& shell);
  bool save(Shell& shell);
  int newNote();
  void deleteNote(int note);
  void moveToFront(int note);
  bool insert(const char* utf8, int bytes);
  void erase();  // efface le caractère avant le curseur
  void title(int note, char* out, int maxChars, int line) const;

  // Éditeur
  void openNote(int note);
  void closeNote(Shell& shell);
  void layout();
  int lineOf(int cursor) const;
  int columnOf(int cursor, int line) const;
  int lineEnd(int line) const;
  int offsetAt(int line, int column) const;
  void updateEdit(Shell& shell, const Input& in, uint32_t dtMs);
  void typeKey(const Input& in);
  void buildPalette();

  void drawList(Canvas& c, const Palette& p) const;
  void drawEdit(Canvas& c, const Palette& p) const;
  void drawPalette(Canvas& c, const Palette& p) const;

  Shell* m_shell = nullptr;
  bool m_storageOk = false;
  bool m_full = false;  // espace de fichiers plein : sauvegarde impossible
  Screen m_screen = Screen::List;
  float m_time = 0, m_screenMs = 0;

  // En mémoire comme dans le fichier : une sauvegarde = une seule écriture.
  struct File {
    char magic[4];
    uint16_t count;
    uint16_t total;
    uint16_t len[kMaxNotes];
    char text[kCap];
  };
  static_assert(sizeof(File) == kRecordSize, "lwnotes.sav");
  File m_file;

  // Liste
  int m_sel = 0;  // 0 : « Nouvelle note », puis les notes
  Spring m_listScroll, m_listHl;
  bool m_confirmDelete = false;

  // Édition
  int m_note = -1;
  int m_cursor = 0;
  bool m_modified = false;   // depuis l'ouverture (remonte la note en tête)
  bool m_dirty = false;      // pas encore enregistré
  float m_saveMs = 0;
  Mode m_mode = Mode::Lower;
  bool m_shiftOnce = true;   // majuscule automatique en début de note
  uint16_t m_lines[kMaxLines];
  int m_lineCount = 0;
  Spring m_scroll;
  float m_blinkMs = 0;
  char m_toast[40] = {};
  float m_toastMs = 0;

  // Palette de symboles
  bool m_paletteOpen = false;
  int m_paletteSel = 0;
  uint32_t m_palette[kMaxPalette];
  int m_paletteCount = 0;
};

}  // namespace lw
