#pragma once

#include <stddef.h>
#include <stdint.h>

#include "core/color.h"
#include "core/wallpaper.h"

namespace lw {

struct Theme;

// Thèmes et fonds d'écran installés avec l'app (section THEM des données
// externes du .nwa, produite par scripts/pack-themes.js ou le site). Lecture
// seule, directement en mémoire flash : aucune copie en RAM.
//
// Format (petit-boutiste, docs/format-donnees.md) :
//   "LWT2" (ou "LWT1"), u16 nbThèmes, u16 nbImages
//   nbThèmes x 64 octets : nom[20], 7 couleurs RGB (haut, bas, accent,
//     surface, texte, texte secondaire, teinte du verre), i8 image, u8 voile,
//     flou, opacité verre, arrondi, police, ombre, halos, par défaut, image voilée
//   LWT2 : nbImages x 32 octets : nom[20], u32 position, u32 taille, u8 format
//   LWT1 : nbImages x 24 octets : nom[20], u32 position (format brut)
//   images : 320x240, brutes (RGB565) ou compressées (BC1, core/wallpaper.h)
class Library {
 public:
  static constexpr int kMaxWallpapers = 16;  // images utilisateur
  static constexpr int kMaxEntries = 24;     // + images précalculées (nom « \x01... »)

  void load(const uint8_t* data, size_t size);

  int themeCount() const { return m_themeCount; }
  void readTheme(int index, Theme& out) const;
  bool isDefault(int index) const;

  int wallpaperCount() const { return m_wallpaperCount; }  // images utilisateur
  Image wallpaper(int index) const;
  const char* wallpaperName(int index) const;

  // Image brute du thème `index` déjà voilée (précalculée par l'ancien
  // pack-themes.js), si le thème `t` a toujours l'image, le voile et le
  // dégradé d'origine. Les images BC1 n'en ont pas besoin (voile par bloc).
  const Color* bakedWallpaper(int index, const Theme& t) const;

 private:
  static constexpr size_t kHeaderSize = 8, kThemeSize = 64;

  const uint8_t* themeRecord(int index) const { return m_data + kHeaderSize + index * kThemeSize; }
  const uint8_t* wallpaperEntry(int index) const {
    return m_data + kHeaderSize + m_themeCount * kThemeSize + index * m_entrySize;
  }
  Image entryImage(int index) const;

  const uint8_t* m_data = nullptr;
  int m_themeCount = 0;
  int m_wallpaperCount = 0;
  int m_entryCount = 0;
  int m_entrySize = 24;
};

}  // namespace lw
