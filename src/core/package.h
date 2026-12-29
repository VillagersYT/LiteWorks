#pragma once

#include <stddef.h>
#include <stdint.h>

namespace lw {

// Données externes au format LWPK (voir docs/format-donnees.md) : sections
// THEM (thèmes, format LWT1), CONF (configuration), PLUG (plugins script),
// FICH (paquets de fiches de révision, format FCH1).
// Un ancien fichier LWT1 nu est lu comme une section THEM seule.
// Lecture seule, en place dans la mémoire flash.
class Package {
 public:
  static constexpr int kMaxPlugins = 8;
  static constexpr int kBuiltinCount = 27;
  static constexpr uint32_t kAllBuiltins = (1u << kBuiltinCount) - 1;

  struct Plugin {
    char id[17];
    char name[25];
    char description[41];
    uint32_t tint;
    const uint8_t* code;
    uint32_t codeSize;
    const uint8_t* icon;  // 32x32, 1 bit par pixel (128 octets)
  };

  void load(const uint8_t* data, size_t size);

  const uint8_t* themes(size_t& size) const {
    size = m_themesSize;
    return m_themes;
  }
  // CONF : extensions intégrées installées / activées par défaut.
  uint32_t installedBuiltins() const { return m_installed; }
  uint32_t defaultBuiltins() const { return m_defaults; }
  bool hasDefaultBuiltins() const { return m_hasDefaults; }
  // Nombre d'extensions intégrées que le fichier disait connaître (clé 4) :
  // un fichier d'une autre disposition ne doit pas imposer ses bits.
  int confBuiltins() const { return m_confBuiltins; }
  const char* label() const { return m_label; }

  // FICH : paquets de fiches (lus par l'app Fiches), nullptr si absent.
  const uint8_t* decks(size_t& size) const {
    size = m_decksSize;
    return m_decks;
  }

  int pluginCount() const { return m_pluginCount; }
  const Plugin& plugin(int i) const { return m_plugins[i]; }

 private:
  void readConf(const uint8_t* p, size_t size);
  void readPlugins(const uint8_t* p, size_t size);

  const uint8_t* m_themes = nullptr;
  size_t m_themesSize = 0;
  const uint8_t* m_decks = nullptr;
  size_t m_decksSize = 0;
  uint32_t m_installed = kAllBuiltins;
  uint32_t m_defaults = 0;
  bool m_hasDefaults = false;
  int m_confBuiltins = kBuiltinCount;  // extensions décrites par CONF (clé 4)
  char m_label[33] = {};
  Plugin m_plugins[kMaxPlugins];
  int m_pluginCount = 0;
};

}  // namespace lw
