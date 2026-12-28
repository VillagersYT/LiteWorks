#pragma once

#include "core/canvas.h"

namespace lw {

// Pièces d'échecs vectorielles (anticrénelées, toutes tailles), dessinées à
// partir de formes arrondies : utilisées par le plateau, la promotion, les
// pièces prises et l'icône de l'app.
// type : 1 pion, 2 cavalier, 3 fou, 4 tour, 5 dame, 6 roi. color : 0 / 1.
// style : 0 classique, 1 jetons à lettres.
void drawChessPiece(Canvas& c, int type, int color, float cx, float cy, float size, uint8_t alpha = 255,
                    int style = 0);

}  // namespace lw
