#pragma once

#include "core/canvas.h"
#include "core/input.h"
#include "core/theme.h"

namespace lw {

class Shell;

// Une application LiteWorks. Pour en ajouter une : dériver de App, puis
// l'enregistrer dans main.cpp. Le lanceur, les transitions et le thème sont
// gérés par le Shell.
class App {
 public:
  virtual const char* name() const = 0;
  virtual const char* description() const = 0;
  virtual Color tint() const = 0;  // couleur de la tuile et de la transition
  // Icône vectorielle blanche, centrée en (cx, cy), de côté `size`.
  virtual void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const = 0;

  virtual void enter(Shell&) {}
  // Renvoie true si l'écran doit être redessiné. Pour sortir : finish(shell).
  virtual bool update(Shell& shell, const Input& in, uint32_t dtMs) = 0;
  virtual void draw(Canvas& c, const Palette& p) const = 0;

  // Tuile « Quitter » : ouvrir cette app propose de sortir de LiteWorks.
  virtual bool exitsLiteWorks() const { return false; }
  // Partie en cours (ni en pause, ni dans un menu, ni terminée). Le Shell
  // protège alors la partie : HOME est ignoré, ON/OFF et Retour appellent
  // pause() au lieu d'éteindre / de sortir. Depuis la pause, tout redevient
  // normal (éteindre, Retour selon le jeu).
  virtual bool playing() const { return false; }
  // Met la partie en pause (affiche l'écran de pause du jeu).
  virtual void pause() {}
  // HOME désactivé (par défaut : pendant une partie).
  virtual bool blocksHome() const { return playing(); }
  // Saisie de texte en cours : x,n,t sert à taper (pas au compteur ms/image).
  virtual bool usesXnt() const { return false; }
  // Dossier de l'accueil où ranger l'app la première fois (« Mini-jeux »,
  // « Mini-jeux/Arcade »...), nullptr : directement sur l'accueil.
  virtual const char* defaultFolder() const { return nullptr; }

  // App affichée à l'intérieur d'une autre (ex. Thèmes dans Paramètres) :
  // finish() lève alors ce drapeau au lieu de revenir à l'accueil.
  void embedIn(bool* doneFlag) { m_doneFlag = doneFlag; }

 protected:
  ~App() = default;
  void finish(Shell& shell);

 private:
  bool* m_doneFlag = nullptr;
};

}  // namespace lw
