#pragma once

#include <stddef.h>
#include <stdint.h>

namespace lw {

// Accès à l'espace de fichiers de la calculatrice (celui des scripts Python),
// au format du système : signature 0xBADD0BEE puis une suite d'enregistrements
// [u16 taille totale][nom\0][données], terminée par une taille nulle.
//
// D'après NumWorks Extapp Storage (Yaya-Cout, BSD / MIT), avec en plus :
// vérification des bornes à chaque lecture, et mise à jour sur place d'un
// enregistrement de même taille (aucun autre fichier n'est jamais déplacé).
class RecordStore {
 public:
  RecordStore(uint8_t* base, uint32_t size) : m_base(base), m_size(size) {}

  bool valid() const;
  uint32_t used() const;
  uint32_t size() const { return m_size; }

  const uint8_t* find(const char* name, size_t& length) const;
  // Zone de données d'un enregistrement de `length` octets, créée (à zéro) si
  // besoin. S'il existe avec une autre taille : effacement puis création.
  // nullptr si l'espace est invalide ou plein.
  uint8_t* reserve(const char* name, size_t length);
  bool write(const char* name, const uint8_t* data, size_t length);

 private:
  uint8_t* recordFor(const char* name) const;
  uint8_t* nextFree() const;
  uint16_t sizeAt(const uint8_t* p) const { return (uint16_t)(p[0] | (p[1] << 8)); }
  bool erase(uint8_t* record);

  uint8_t* m_base;
  uint32_t m_size;
};

}  // namespace lw
