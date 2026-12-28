#include "core/home_layout.h"

namespace lw {

const uint32_t kFolderColors[kFolderColorCount] = {0xE11D48, 0xF97316, 0xEAB308, 0x22C55E,
                                                   0x06B6D4, 0x3B82F6, 0x8B5CF6, 0x64748B};

uint32_t homeKey(const char* name) {
  uint32_t h = 2166136261u;
  for (const char* p = name; *p; p++) {
    h ^= (uint8_t)*p;
    h *= 16777619u;
  }
  return h;
}

int HomeLayout::nodeOfFolder(int folder) const {
  for (int i = 0; i < count; i++) {
    if (nodes[i].folder && (int)nodes[i].key == folder) return i;
  }
  return -1;
}

int HomeLayout::depth(uint8_t container) const {
  int d = 0;
  for (int guard = 0; container != kHome && guard < kMaxFolders; guard++) {
    int n = nodeOfFolder(container);
    if (n < 0) break;
    d++;
    container = nodes[n].parent;
  }
  return d;
}

// Niveaux de dossiers dans le sous-arbre : 0 pour une app, 1 pour un dossier
// sans sous-dossier...
int HomeLayout::height(int node) const {
  if (!nodes[node].folder) return 0;
  int h = 0;
  uint8_t f = (uint8_t)nodes[node].key;
  for (int i = 0; i < count; i++) {
    if (nodes[i].parent == f && nodes[i].folder) {
      int c = height(i);
      if (c > h) h = c;
    }
  }
  return 1 + h;
}

int HomeLayout::relocate(int index, int before) {
  Node t = nodes[index];
  if (before > index) {
    for (int i = index; i < before - 1; i++) nodes[i] = nodes[i + 1];
    nodes[before - 1] = t;
    return before - 1;
  }
  for (int i = index; i > before; i--) nodes[i] = nodes[i - 1];
  nodes[before] = t;
  return before;
}

static bool canEnter(const HomeLayout& l, int node, uint8_t folder) {
  return l.depth(folder) + l.height(node) <= HomeLayout::kMaxDepth;
}

bool HomeLayout::moveDown(int n) {
  uint8_t p = nodes[n].parent;
  int s = -1;
  for (int j = n + 1; j < count; j++) {
    if (nodes[j].parent == p) {
      s = j;
      break;
    }
  }
  if (s >= 0) {
    if (nodes[s].folder && canEnter(*this, n, (uint8_t)nodes[s].key)) {
      // Devient le premier enfant du dossier suivant.
      uint8_t f = (uint8_t)nodes[s].key;
      nodes[n].parent = f;
      int first = -1;
      for (int j = 0; j < count; j++) {
        if (j != n && nodes[j].parent == f) {
          first = j;
          break;
        }
      }
      relocate(n, first >= 0 ? first : s + 1);
    } else {
      relocate(n, s + 1);
    }
    return true;
  }
  return moveOut(n);
}

bool HomeLayout::moveUp(int n) {
  uint8_t p = nodes[n].parent;
  int s = -1;
  for (int j = n - 1; j >= 0; j--) {
    if (nodes[j].parent == p) {
      s = j;
      break;
    }
  }
  if (s >= 0) {
    if (nodes[s].folder && canEnter(*this, n, (uint8_t)nodes[s].key)) {
      // Devient le dernier enfant du dossier précédent.
      uint8_t f = (uint8_t)nodes[s].key;
      nodes[n].parent = f;
      int last = -1;
      for (int j = 0; j < count; j++) {
        if (j != n && nodes[j].parent == f) last = j;
      }
      relocate(n, (last >= 0 ? last : s) + 1);
    } else {
      relocate(n, s);
    }
    return true;
  }
  if (p == kHome) return false;
  // Premier du dossier : il en sort, juste avant le dossier.
  int fn = nodeOfFolder(p);
  if (fn < 0) return false;
  nodes[n].parent = nodes[fn].parent;
  relocate(n, fn);
  return true;
}

bool HomeLayout::moveOut(int n) {
  uint8_t p = nodes[n].parent;
  if (p == kHome) return false;
  int fn = nodeOfFolder(p);
  if (fn < 0) return false;
  nodes[n].parent = nodes[fn].parent;
  // Juste après le dossier (et après tout son contenu dans la liste, pour
  // rester lisible ; seul l'ordre entre frères compte).
  relocate(n, fn + 1);
  return true;
}

int HomeLayout::createFolder(const char* name, int color) {
  if (count >= kMaxNodes) return -1;
  int f = -1;
  for (int i = 0; i < kMaxFolders && f < 0; i++) {
    if (!folders[i].used) f = i;
  }
  if (f < 0) return -1;
  Folder& d = folders[f];
  int k = 0;
  for (; name[k] && k < kNameSize - 1; k++) d.name[k] = name[k];
  for (; k < kNameSize; k++) d.name[k] = 0;
  d.color = color;
  d.used = 1;
  Node& node = nodes[count++];
  node.key = (uint32_t)f;
  node.parent = kHome;
  node.folder = 1;
  return count - 1;
}

void HomeLayout::deleteFolder(int node) {
  if (node < 0 || node >= count || !nodes[node].folder) return;
  uint8_t f = (uint8_t)nodes[node].key;
  uint8_t parent = nodes[node].parent;
  // Les enfants prennent la place du dossier, dans leur ordre.
  for (int j = 0; j < count; j++) {
    if (nodes[j].parent != f) continue;
    nodes[j].parent = parent;
    if (j > node) {
      relocate(j, node);
      node++;
    }
  }
  for (int i = node; i < count - 1; i++) nodes[i] = nodes[i + 1];
  count--;
  folders[f].used = 0;
}

}  // namespace lw
