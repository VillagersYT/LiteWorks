#pragma once

#include <stdint.h>

namespace lw {

// Réglages, records et parties en cours des jeux. Sauvegardés à part, dans
// le fichier lwgames.sav (taille fixe, réécrit sur place), par Persistence.

struct ChessPrefs {
  int mode = 0;        // 0 contre l'ordi, 1 deux joueurs, 2 ordi contre ordi
  int color = 0;       // contre l'ordi : 0 Blancs, 1 Noirs, 2 au hasard
  int level = 3;       // 0..9
  int level2 = 5;      // ordi contre ordi : niveau des Noirs
  int clock = 0;       // pendule : index dans kChessClocks (0 = sans)
  int increment = 0;   // index dans kChessIncrements
  int board = 0;       // couleurs du plateau
  int hints = 1;       // coups possibles affichés
  int coords = 1;      // coordonnées
  int flip = 1;        // deux joueurs : le plateau se retourne
  int undo = 1;        // annulation autorisée
  int help = 1;        // indices autorisés
  int autoQueen = 0;   // promotion directe en dame
  int anim = 1;        // pièces animées
  int lastMove = 1;    // dernier coup surligné
  int pieces = 0;      // style des pièces
};

struct ChessSaved {
  int active = 0;      // partie en cours à reprendre
  int mode = 0;
  int human = 1;       // bit 0 : Blancs humains, bit 1 : Noirs humains
  int level[2] = {3, 3};
  int timed = 0;
  int clockMs[2] = {0, 0};
  int incrementMs = 0;
  int flipped = 0;
  int count = 0;
  uint16_t moves[400] = {};
};

struct GameStats {
  int wins = 0, draws = 0, losses = 0;
};

struct Connect4Prefs {
  int mode = 0;     // 0 contre l'ordi, 1 deux joueurs
  int level = 2;    // 0..4
  int first = 0;    // 0 vous, 1 l'ordi, 2 à tour de rôle
  int colors = 0;   // jeu de couleurs
  int nextFirst = 0;
  GameStats stats[5];
};

struct G2048Data {
  int size = 1;     // 0 : 3x3, 1 : 4x4, 2 : 5x5
  int undo = 1;     // annulation d'un coup
  int best[3] = {0, 0, 0};
  int bestTile[3] = {0, 0, 0};
  // Partie en cours (exposants, 0 = vide).
  int savedSize = -1;
  int savedScore = 0;
  uint8_t cells[28] = {};
};

struct MinesPrefs {
  int level = 0;    // 0 facile, 1 moyen, 2 difficile
  int flagKey = 0;  // inutilisé (réservé)
  int best[3] = {0, 0, 0};  // meilleurs temps en dixièmes de seconde (0 = aucun)
  int played[3] = {0, 0, 0};
  int won[3] = {0, 0, 0};
};

// Tuile « Mini-jeux » : réglages et records des 10 petits jeux.
struct MiniGamesData {
  int valid = 1;  // 0 dans une sauvegarde d'avant les mini-jeux : valeurs par défaut
  // Réflexion
  int sudokuLevel = 0, sudokuErrors = 1;
  int sudokuBest[3] = {0, 0, 0};  // dixièmes de seconde
  int sudokuSolved[3] = {0, 0, 0};
  int tttMode = 0, tttLevel = 1;
  GameStats ttt;
  // Arcade
  int blocksStartLevel = 0, blocksGhost = 1, blocksBest = 0;
  int breakoutBest = 0, breakoutLives = 1;  // 0 : 1 vie, 1 : 3 vies, 2 : 5 vies
  int pongMode = 0, pongLevel = 1, pongPoints = 2;  // 0 : 3, 1 : 5, 2 : 7, 3 : 11 points
  GameStats pong;
  // Adresse
  int flyBest = 0, flySpeed = 1;
  int dodgeBest = 0, dodgeSpeed = 1;
  // Cartes et plateau
  int solitaireDraw = 0, solitairePlayed = 0, solitaireWon = 0, solitaireBestMoves = 0;
  int checkersMode = 0, checkersLevel = 1, checkersSize = 0, checkersMajority = 1;
  GameStats checkers;
  int navalLevel = 1;
  GameStats naval;
  int reserved[12] = {};
};

// Six mini-jeux de la v1.1 (zéro dans les anciennes sauvegardes : voir valid).
struct MiniGames2Data {
  int valid = 1;
  // Reversi (cartes et plateau)
  int reversiMode = 0, reversiLevel = 1, reversiHints = 1, reversiFirst = 0;  // first : 0 vous, 1 l'ordi
  GameStats reversi;
  // Code secret (réflexion)
  int codeLevel = 0, codeRepeat = 0;  // 6 / 7 / 8 couleurs ; doublons permis
  int codePlayed = 0, codeWon = 0;
  int codeBest[3] = {0, 0, 0};  // moins d'essais (0 = aucun)
  // Taquin (réflexion)
  int taquinSize = 1;  // 3x3, 4x4, 5x5
  int taquinBestMoves[3] = {0, 0, 0};
  int taquinBestTime[3] = {0, 0, 0};  // dixièmes de seconde
  // Pendu (réflexion)
  int penduLevel = 1;  // 0 facile (1re et dernière lettres), 1 normal
  int penduPlayed = 0, penduWon = 0, penduStreak = 0, penduBestStreak = 0;
  // Mémoire (adresse)
  int memoSize = 0;  // 4x4, 4x5, 6x6
  int memoBestTime[3] = {0, 0, 0};  // dixièmes de seconde
  int memoBestMoves[3] = {0, 0, 0};
  // Astéro (arcade)
  int asteroBest = 0, asteroLives = 1;  // 0 : 1 vie, 1 : 3 vies, 2 : 5 vies
  int reserved[8] = {};
};

struct GameData {
  char magic[4] = {'L', 'W', 'G', '1'};
  uint32_t version = 2;
  ChessPrefs chess;
  ChessSaved chessGame;
  GameStats chessStats[10];   // contre l'ordi, par niveau
  Connect4Prefs connect4;
  G2048Data g2048;
  MinesPrefs mines;
  // Ajout de la v0.10 (zéro dans les anciennes sauvegardes : voir valid).
  MiniGamesData mini;
  // Ajout de la v1.1 (zéro dans les anciennes sauvegardes : voir valid).
  MiniGames2Data mini2;
};

}  // namespace lw
