#pragma once

#include <stdint.h>

#include "core/canvas.h"

namespace lw {
struct Palette;
}

namespace lw::script {

// Liste d'affichage d'un plugin. Le script ne dessine jamais directement :
// Drawable::draw est appelé une fois par bande de l'écran et ne doit rien
// modifier, alors que le script tourne pendant update(). Les fonctions de
// dessin du script ajoutent donc des commandes ici, et l'app les rejoue sur
// chaque bande.
//
// Une image commence au premier dessin d'une mise à jour (la liste précédente
// est alors effacée) ; une mise à jour qui ne dessine rien garde l'image
// précédente. Une empreinte permet de ne redessiner que si l'image a changé.
class DisplayList {
 public:
  static constexpr int kMaxCommands = 192;
  static constexpr int kTextBytes = 768;

  enum Kind : uint8_t { Clear, Rect, RoundRect, Circle, Ring, Line, Text, TextCenter, Background, Glass };

  // Coordonnées en quarts de pixel (animations au sous-pixel), bornées.
  struct Command {
    uint8_t kind;
    uint8_t size;   // taille du texte
    uint16_t color;  // RGB565
    int16_t v[5];
  };

  void reset();
  void beginFrame() { m_frameStarted = false; }
  // Fin de la mise à jour : true si l'image est différente de la précédente.
  bool endFrame();

  // Renvoient false si la liste est pleine.
  bool add(Kind kind, uint16_t color, const float* values, int count, uint8_t size = 0);
  bool addText(Kind kind, const char* text, int length, float x, float y, int size, uint16_t color);

  int count() const { return m_count; }
  const Command& command(int i) const { return m_commands[i]; }
  // Texte d'une commande Text / TextCenter.
  const char* text(const Command& cmd) const { return m_text + cmd.v[2]; }
  // L'image commence par recouvrir tout l'écran (clear ou background).
  bool coversScreen() const {
    return m_count > 0 && (m_commands[0].kind == Clear || m_commands[0].kind == Background);
  }
  void replay(Canvas& c, const Palette& p) const;

 private:
  void start();
  static int16_t quarter(float v);

  Command m_commands[kMaxCommands];
  char m_text[kTextBytes];
  int m_count;
  int m_textUsed;
  uint32_t m_hash;      // empreinte de l'image en cours de construction
  uint32_t m_lastHash;  // empreinte de la dernière image affichée
  bool m_frameStarted;
  bool m_shown;  // une image a déjà été montrée
};

}  // namespace lw::script
