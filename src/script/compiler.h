#pragma once

#include <stdint.h>

#include "script/bytecode.h"

// Compilateur LiteScript en C++ : portage de web/js/litescript/compiler.js,
// même langage et même bytecode LSB1 (octet pour octet en mode Programme,
// vérifié par scripts/lsc-compare-test.sh). Sert à la console Python de la
// calculatrice (mode Console : une entrée à la fois, dans le contexte des
// variables et fonctions déjà définies).
//
// Mémoire statique uniquement (fournie par l'appelant), sans exceptions ni
// libm ; récursion bornée (« programme trop imbriqué »).
//
// Différences voulues avec le compilateur JS (messages d'erreur seulement) :
//  - les erreurs de compilation sont cherchées après TOUTES les erreurs de
//    syntaxe (comme en JS), mais une source trop grosse pour les réserves
//    (noeuds, textes...) donne « programme trop long » ;
//  - « le nombre ... » cite le nombre tel qu'il est écrit dans la source ;
//  - lettres hors ASCII acceptées dans les noms : Latin, grec, cyrillique
//    (U+00C0 à U+1FFF sauf × et ÷, plus ª µ º) ;
//  - colonnes comptées en caractères (comme le JS hors emoji) ;
//  - un nom fait 255 octets au plus.
namespace lw::script {

struct CompileError {
  int line;
  int column;
  char message[128];
};

// Image LSB1 à régions fixes : en-tête, puis tables et code à des places
// réservées (le format le permet : chaque table est repérée par son
// décalage). La console la complète entrée après entrée.
struct ImageLimits {
  uint16_t functions;    // <= 255
  uint16_t strings;
  uint16_t globals;      // <= 128
  uint32_t stringBytes;  // octets des textes (longueurs comprises)
  uint32_t code;         // <= 65535
  uint32_t lines;        // entrées de la table des lignes
};

class Image {
 public:
  // Taille nécessaire pour ces limites.
  static uint32_t sizeFor(const ImageLimits& limits);
  // false si le tampon est trop petit.
  bool init(uint8_t* buffer, uint32_t size, const ImageLimits& limits);
  void clear();          // vide (fonction 0 seule, sans code)
  void writeHeader(uint16_t update, uint16_t onBack);

  const uint8_t* data() const { return m_buf; }
  uint32_t size() const { return m_size; }
  const ImageLimits& limits() const { return m_limits; }

  // Textes.
  int findString(const char* s, int n) const;
  int addString(const char* s, int n);  // -1 : table pleine
  void stringAt(int index, const char*& s, int& n) const;

  // Fonctions : début, paramètres, locales, nom.
  void setFunction(int i, uint32_t start, uint8_t params, uint8_t locals, uint16_t name);
  uint32_t functionStart(int i) const;
  uint8_t functionParams(int i) const;
  uint16_t functionName(int i) const;
  void setGlobalName(int i, uint16_t str);
  uint16_t globalName(int i) const;

  // Code et lignes.
  uint8_t* code() { return m_buf + m_offCode; }
  const uint8_t* code() const { return m_buf + m_offCode; }
  uint8_t* lineAt(int i) { return m_buf + m_offLines + i * 4; }

  // Retire le code [start, end) : décale le code suivant, corrige les sauts,
  // les débuts de fonctions et la table des lignes.
  void removeCode(uint32_t start, uint32_t end);
  // Fin du code de la fonction i (début de la fonction suivante en mémoire).
  uint32_t functionEnd(int i) const;

  uint16_t functionCount = 0;
  uint16_t stringCount = 0;
  uint16_t globalCount = 0;
  uint32_t stringBytes = 0;
  uint32_t codeSize = 0;
  uint32_t lineCount = 0;
  // Console : début du code et des lignes de l'entrée en cours (retirés après
  // son exécution).
  uint32_t entryCode = 0;
  uint32_t entryLines = 0;

 // Réservé au compilateur.
  uint8_t* m_buf = nullptr;
  uint32_t m_size = 0;
  ImageLimits m_limits = {};
  uint32_t m_offFunctions = 0, m_offStrings = 0, m_offNames = 0, m_offStringData = 0, m_offCode = 0,
           m_offLines = 0;
};

// Noeud de l'arbre syntaxique (réserve fournie par l'appelant).
struct Node {
  uint8_t kind;
  uint8_t op;
  uint16_t line;
  uint16_t col;
  uint16_t a, b, c;
  uint16_t next;  // suivant dans une liste (instructions, arguments...)
  uint16_t aux;
  int32_t value;
};

// Nom repéré dans la source (mode Programme).
struct SourceName {
  uint32_t offset;
  uint16_t length;  // 0 : variable cachée (compteur de for)
  uint16_t extra;
};

class Compiler {
 public:
  enum class Mode : uint8_t { Program, Console };

  struct Workspace {
    Node* nodes;
    int nodeCapacity;
    // État du compilateur (scratchSize() octets, alignés sur 8) ; nullptr :
    // sur la pile.
    void* scratch;
    // Mode Programme : noms des globales et des fonctions (sinon nullptr).
    SourceName* globalNames;
    SourceName* functionNames;
  };

  // Mode Programme : compile tout un plugin et écrit le fichier LSB1 compact
  // (identique au compilateur JS) dans out. `image` sert de tampon de travail.
  static bool compileProgram(const char* src, int length, Image& image, Workspace& ws, uint8_t* out,
                             uint32_t outCapacity, uint32_t& outSize, CompileError& error);

  // Mode Console : compile une entrée dans l'image de la session. En cas de
  // succès, la fonction 0 contient le code de l'entrée (à exécuter, puis à
  // retirer avec dropEntry). En cas d'erreur, l'image est remise dans l'état
  // d'avant. `answerGlobal` : numéro de la globale « _ ».
  static bool compileEntry(const char* src, int length, Image& image, Workspace& ws, CompileError& error);
  // Retire le code de l'entrée (fonction 0) après son exécution.
  static void dropEntry(Image& image);
  // Taille de l'état du compilateur (Workspace::scratch).
  static uint32_t scratchSize();
  // Prépare une session vide : fonction 0, globale « _ » (numéro 0).
  static bool initSession(Image& image);

};

}  // namespace lw::script
