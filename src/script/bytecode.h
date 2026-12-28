#pragma once

#include <stdint.h>

// Format du bytecode LiteScript (« LSB1 »), produit par le compilateur
// web/js/litescript/compiler.js. Décrit dans docs/litescript.md.
// Les numéros ci-dessous doivent rester identiques à ceux du compilateur.
namespace lw::script {

constexpr uint16_t kFormatVersion = 1;
constexpr uint32_t kHeaderSize = 48;
constexpr uint16_t kNoFunction = 0xFFFF;

// En-tête (petit-boutiste) :
//   0  "LSB1"           4  u16 version       6  u16 options (0)
//   8  u16 nbGlobales   10 u16 nbFonctions   12 u16 nbTextes
//   14 u16 fonction update (0xFFFF : aucune)  16 u16 fonction on_back
//   18 u16 réservé      20 u32 table des fonctions (nb x 8)
//   24 u32 table des textes (nb x u32 : décalage d'un u16 longueur + octets)
//   28 u32 noms des globales (nb x u16 : numéro de texte)
//   32 u32 code         36 u32 taille du code
//   40 u32 table des lignes (nb x [u16 position dans le code, u16 ligne])
//   44 u32 nb de lignes
// Fonction : u32 début (dans le code), u8 nbParamètres, u8 nbLocales,
// u16 nom (numéro de texte). La fonction 0 est le programme principal.

enum Op : uint8_t {
  OpPushNone = 1,
  OpPushTrue,
  OpPushFalse,
  OpPushInt8,     // i8
  OpPushInt32,    // i32
  OpPushFloat,    // f32
  OpPushStr,      // u16 texte
  OpLoadLocal,    // u8
  OpStoreLocal,   // u8
  OpLoadGlobal,   // u8
  OpStoreGlobal,  // u8
  OpPop,
  OpDup,
  OpDup2,
  OpAdd,
  OpSub,
  OpMul,
  OpDiv,
  OpFloorDiv,
  OpMod,
  OpPow,
  OpEq,
  OpNe,
  OpLt,
  OpLe,
  OpGt,
  OpGe,
  OpBitAnd,
  OpBitOr,
  OpBitXor,
  OpShl,
  OpShr,
  OpNeg,
  OpNot,
  OpBitNot,
  OpJump,            // u16 cible
  OpJumpIfFalse,     // u16 (dépile)
  OpJumpIfFalseOrPop,  // u16 (and : garde la valeur si on saute)
  OpJumpIfTrueOrPop,   // u16 (or)
  OpCall,         // u16 fonction, u8 nb d'arguments
  OpCallBuiltin,  // u8 fonction intégrée, u8 nb d'arguments
  OpReturn,
  OpReturnNone,
  OpBuildList,  // u8 nb d'éléments
  OpIndexGet,
  OpIndexSet,   // conteneur, indice, valeur
  OpRangeTest,  // compteur, fin, pas -> booléen
  OpCount
};

// Taille des opérandes de chaque opcode, en octets.
constexpr uint8_t operandSize(uint8_t op) {
  switch (op) {
    case OpPushInt8:
    case OpLoadLocal:
    case OpStoreLocal:
    case OpLoadGlobal:
    case OpStoreGlobal:
    case OpBuildList:
      return 1;
    case OpPushStr:
    case OpJump:
    case OpJumpIfFalse:
    case OpJumpIfFalseOrPop:
    case OpJumpIfTrueOrPop:
    case OpCallBuiltin:
      return 2;
    case OpCall:
      return 3;
    case OpPushInt32:
    case OpPushFloat:
      return 4;
    default:
      return 0;
  }
}

enum Builtin : uint8_t {
  BLen = 0,
  BStr,
  BInt,
  BFloat,
  BAbs,
  BMin,
  BMax,
  BRound,
  BFloor,
  BSqrt,
  BSin,
  BCos,
  BAtan2,
  BRandom,
  BMillis,
  BRgb,
  BKeyDown,
  BKeyPressed,
  BClear,
  BRect,
  BRoundRect,
  BCircle,
  BRing,
  BLine,
  BText,
  BTextCenter,
  BTextWidth,
  BBackground,
  BGlass,
  BStoreGet,
  BStoreSet,
  BExit,
  BAppend,  // liste.append(x)
  BPop,     // liste.pop([i])
  BAccent,  // constantes de thème
  BTextColor,
  BTextDim,
  BSurface,
  BuiltinCount
};

// Fonctions intégrées propres à la console (numéros >= kConsoleFirst, refusés
// par la machine virtuelle pour un plugin). Ordre libre : le bytecode de la
// console n'est jamais enregistré.
enum ConsoleBuiltin : uint8_t {
  kConsoleFirst = 64,
  CPrint = kConsoleFirst,
  CEcho,  // valeur d'une expression tapée dans la console (affichée, gardée dans _)
  CTan, CAsin, CAcos, CAtan, CExp, CLog, CLog10, CCeil, CDegrees, CRadians, CHypot,
  CGcd, CLcm, CIsPrime, CFactor, CDivisors, CFact, CComb, CPerm,
  CBin, CHex, COct, CIntBase,
  CRandint, CChoice, CUniform, CShuffle,
  CSum, CSorted, CMean, CMedian, CVariance, CStdev, CReversed, CList, CRange,
  CUpper, CLower, COrd, CChr, CStrip, CSplit, CJoin, CReplace, CFind, CCount, CIndex,
  CStartsWith, CEndsWith, CInsert, CRemove, CSort, CReverse,
  CSlice, CContains,
  CConvert, CC2F, CF2C, CTime, CHelp, CType, CRound2, CBool, CPow,
  kConsoleEnd
};

}  // namespace lw::script
