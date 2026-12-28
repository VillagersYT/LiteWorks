// Format et principe repris de NumWorks Extapp Storage,
// https://framagit.org/Yaya.Cout/numworks-extapp-storage (licence BSD ou MIT).
#include "core/record_store.h"

#include <string.h>

namespace lw {

static constexpr uint8_t kMagic[4] = {0xBA, 0xDD, 0x0B, 0xEE};

bool RecordStore::valid() const {
  return m_base && m_size > 8 && memcmp(m_base, kMagic, 4) == 0;
}

// Parcourt les enregistrements ; s'arrête à la taille nulle ou à toute
// incohérence (taille trop petite, dépassement de la zone).
uint8_t* RecordStore::nextFree() const {
  if (!valid()) return nullptr;
  uint8_t* p = m_base + 4;
  uint8_t* end = m_base + m_size;
  while (p + 2 <= end) {
    uint16_t size = sizeAt(p);
    if (size == 0) return p;
    if (size < 3 || p + size > end) return nullptr;
    p += size;
  }
  return nullptr;
}

uint32_t RecordStore::used() const {
  uint8_t* free = nextFree();
  return free ? (uint32_t)(free - m_base) : 0;
}

uint8_t* RecordStore::recordFor(const char* name) const {
  if (!valid()) return nullptr;
  uint8_t* p = m_base + 4;
  uint8_t* end = m_base + m_size;
  size_t nameLength = strlen(name);
  while (p + 2 <= end) {
    uint16_t size = sizeAt(p);
    if (size == 0) return nullptr;
    if (size < 3 || p + size > end) return nullptr;
    if (size >= 2 + nameLength + 1 && memcmp(p + 2, name, nameLength + 1) == 0) return p;
    p += size;
  }
  return nullptr;
}

const uint8_t* RecordStore::find(const char* name, size_t& length) const {
  uint8_t* record = recordFor(name);
  if (!record) return nullptr;
  size_t header = 2 + strlen(name) + 1;
  length = sizeAt(record) - header;
  return record + header;
}

bool RecordStore::erase(uint8_t* record) {
  uint8_t* free = nextFree();
  if (!free) return false;
  uint16_t size = sizeAt(record);
  memmove(record, record + size, (size_t)(free - (record + size)));
  memset(free - size, 0, size);
  return true;
}

uint8_t* RecordStore::reserve(const char* name, size_t length) {
  size_t header = 2 + strlen(name) + 1;
  if (header + length > 0xFFFF) return nullptr;
  uint8_t* record = recordFor(name);
  if (record && sizeAt(record) == header + length) return record + header;  // sur place : rien ne bouge
  if (record && !erase(record)) return nullptr;

  uint8_t* free = nextFree();
  uint8_t* end = m_base + m_size;
  if (!free || free + header + length + 2 > end) return nullptr;
  uint16_t total = (uint16_t)(header + length);
  memset(free, 0, (size_t)(end - free));  // données à zéro et fin de liste
  free[0] = (uint8_t)(total & 0xFF);
  free[1] = (uint8_t)(total >> 8);
  memcpy(free + 2, name, header - 2);
  return free + header;
}

bool RecordStore::write(const char* name, const uint8_t* data, size_t length) {
  uint8_t* target = reserve(name, length);
  if (!target) return false;
  memcpy(target, data, length);
  return true;
}

}  // namespace lw
