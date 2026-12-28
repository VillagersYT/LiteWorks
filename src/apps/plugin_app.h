#pragma once

#include "apps/app.h"
#include "core/package.h"

namespace lw {

// Plugin LiteScript (bytecode des données externes, section PLUG), exécuté
// par la machine virtuelle de src/script/. Une seule machine, partagée : un
// plugin à la fois, rechargé et réinitialisé à chaque ouverture.
//
// Le programme principal du script s'exécute à l'ouverture, puis update(dt) à
// chaque image. Retour quitte le plugin, sauf si son on_back() renvoie True.
// Une erreur du script (ou un bytecode abîmé) affiche un écran d'erreur ;
// Retour quitte alors le plugin.
class PluginApp final : public App {
 public:
  // index : numéro du plugin dans les données externes (pour ses 8 entiers
  // sauvegardés, Shell::pluginStore). plugin peut être nullptr.
  void setPlugin(int index, const Package::Plugin* plugin) {
    m_index = index;
    m_plugin = plugin;
  }
  const Package::Plugin* plugin() const { return m_plugin; }

  const char* name() const override;
  const char* description() const override;
  Color tint() const override;
  void drawIcon(Canvas& c, float cx, float cy, float size, uint8_t alpha) const override;

  void enter(Shell& shell) override;
  bool update(Shell& shell, const Input& in, uint32_t dtMs) override;
  void draw(Canvas& c, const Palette& p) const override;

 private:
  bool active() const;  // la machine virtuelle exécute ce plugin
  void prepareError();  // découpe le message d'erreur en lignes
  void leave(Shell& shell);
  void drawError(Canvas& c, const Palette& p) const;

  int m_index = 0;
  const Package::Plugin* m_plugin = nullptr;
  bool m_firstFrame = false;
  bool m_leaving = false;      // sortie demandée (exit() ou Retour)
  bool m_errorShown = false;   // l'écran d'erreur a été préparé
  float m_errorMs = 0;         // apparition de l'écran d'erreur
};

}  // namespace lw
