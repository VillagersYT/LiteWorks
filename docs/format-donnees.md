# Données externes de LiteWorks : format LWPK

Les données externes du `.nwa` (option `--external-data` de nwlink) contiennent
tout ce que l'utilisateur choisit sur le site / dans le projet : thèmes et
images, plugins script, configuration. LiteWorks les lit en place dans la
mémoire flash (aucune copie en RAM).

Tous les entiers sont **petit-boutistes**. Les décalages sont comptés depuis le
début du bloc indiqué, et alignés sur 4 octets.

## Conteneur

```
0   "LWPK"
4   u16 version      = 1
6   u16 nbSections
8   u32 tailleTotale (octets, conteneur compris)
12  nbSections x 12 octets : tag[4], u32 décalage (depuis le début du fichier), u32 taille
```

Sections connues (une section inconnue est ignorée ; chacune au plus une fois) :

| Tag | Contenu |
|---|---|
| `THEM` | thèmes et images, format **LWT1** ci-dessous, décalages internes comptés depuis le début de la section |
| `CONF` | configuration (enregistrements clé / longueur / valeur) |
| `PLUG` | plugins script |

Compatibilité : un fichier qui commence directement par `LWT1` (ancien
`themes.bin`) est lu comme une section `THEM` seule.

## Section THEM (LWT2)

Écrite par `web/js/lib/lwpk.js` (`buildThemes`), lue par `src/core/library.cpp`.
Décalages comptés depuis le début de la section.

```
0   "LWT2"
4   u16 nbThèmes
6   u16 nbImages
8   nbThèmes x 64 octets :
      0   nom[20]       UTF-8, complété de 0
      20  7 x RGB (3 octets) : haut, bas, accent, surface, texte,
          texte secondaire, teinte du verre
      41  i8 image      index de l'image (-1 : aucune)
      42  u8 voile (%), flou (0-8), opacité du verre (%), arrondi (px),
          police (0 pixel, 1 lisse, 2 points), ombre, halos, par défaut
      50  u8 image voilée précalculée (index, 0xFF : aucune ; images brutes seulement)
      51  réservé (0)
puis nbImages x 32 octets :
      0   nom[20]       UTF-8 ; « voile » = image voilée précalculée
      20  u32 décalage  des données (aligné sur 4)
      24  u32 taille    des données (doit valoir celle du format)
      28  u8 format     0 = brut, 1 = BC1 (inconnu : l'image et les suivantes sont ignorées)
      29  réservé[3]
puis les données des images.
```

Images utilisateur d'abord (16 au maximum), puis les images voilées
précalculées. 16 thèmes au maximum (intégrés compris).

**Format 0, brut** : 320x240 pixels RGB565 (153 600 octets), ligne par ligne.
Une image brute avec voile a une image voilée précalculée (copiée telle quelle
à l'affichage tant que l'image, le voile et le dégradé du thème sont d'origine).
Produit seulement avec `LW_IMAGE_FORMAT=brut node scripts/pack-themes.js …`.

**Format 1, BC1** (défaut, 38 400 octets = 4 bits par pixel) : blocs de 4x4
pixels, ligne de blocs par ligne de blocs (80 x 60 blocs), 8 octets chacun :

```
0   u16 c0, u16 c1   extrémités RGB565
4   u8 indices[4]    un octet par ligne du bloc (haut en premier), 2 bits par
                     pixel, pixel de gauche dans les bits de poids faible
```

Palette du bloc, calculée en RGB565 avec `m(a, b, k)` = a + (b - a) * k / 32
par canal, arrondi (en C : canaux séparés par le masque 0x07E0F81F, +0x02008010
avant le décalage de 5) :

| | indice 0 | 1 | 2 | 3 |
|---|---|---|---|---|
| c0 > c1 | c0 | c1 | m(c0, c1, 11) | m(c0, c1, 21) |
| c0 ≤ c1 | c0 | c1 | m(c0, c1, 16) | noir |

**Voile** (thème avec `voile` > 0, a = voile * 32 / 100 tronqué) : appliqué au
moment du décodage, aux extrémités avant le calcul des couleurs 2 et 3 :
c0' = m(c0, V, a), c1' = m(c1, V, a), et le noir devient m(0, V, a). V est la
couleur du dégradé haut → bas pour la ligne de blocs `by` (milieu : ligne
4·by + 2), arrondie en RGB565 sans trame (une trame de bloc en bloc dessinerait une
grille dans les zones sombres) — `gradientPattern(haut, bas, 4·by + 2, 239, 0)[1]`
de `src/core/canvas.cpp` (seuil de Bayer 8/16 = arrondi).
Pas d'image voilée à stocker : le voile et le dégradé restent modifiables
dans l'éditeur de thèmes sans perte.

L'encodeur (`Image565.encodeBc1`, déterministe) part de l'image tramée en
RGB565 : extrémités par axe principal + moindres carrés + recherche locale,
dans les deux modes, puis indices par tramage Floyd-Steinberg contraint à la
palette de chaque bloc. Décodeurs C (`src/core/wallpaper.cpp`) et JS
(`Image565.decodeBc1`) identiques au bit près (`bash scripts/wallpaper-test.sh`).

**Ancien format LWT1** (toujours lu) : même en-tête avec `"LWT1"`, entrées
d'image de 24 octets (nom[20], u32 décalage), toutes au format brut.

## Section CONF

Suite d'enregistrements `u8 clé, u8 longueur, valeur[longueur]`, jusqu'à la fin
de la section. Clé inconnue : ignorée.

| Clé | Longueur | Valeur |
|---|---|---|
| 1 | 4 | u32 : extensions intégrées **installées** (bit 0 Maths, 1 Temps — minuteur et chronomètre —, 2 Snake, 3 Échecs, 4 Puissance 4, 5 2048, 6 Démineur, 7 Sudoku, 8 Morpion, 9 Blocs, 10 Casse-briques, 11 Pong, 12 Envol, 13 Esquive, 14 Solitaire, 15 Dames, 16 Bataille navale, 17 Reversi, 18 Code secret, 19 Taquin, 20 Pendu, 21 Mémoire, 22 Astéro, 23 Python, 24 Bloc-notes, 25 Fiches, 26 Convertisseur). Une extension non installée n'apparaît ni sur l'accueil ni dans Paramètres. Absent : toutes. |
| 2 | 4 | u32 : extensions intégrées **activées par défaut** (avant toute sauvegarde). Absent : toutes. |
| 3 | n | nom du paquet (UTF-8, affiché dans À propos) |
| 4 | 4 | u32 : nombre d'extensions intégrées décrites par les clés 1 et 2 (10 en v0.9, 20 avec les 10 premiers mini-jeux, 26 depuis la v1.1, 27 avec la console Python, 28 avec le Bloc-notes, 30 avec Fiches et Convertisseur, 27 depuis l'app Temps unique et Maths en tête). Absent alors que 1 ou 2 est présente : 6 (fichier d'avant les jeux). Les extensions au-delà de ce nombre sont installées et activées. Un fichier à l'ancienne disposition (30, avec Horloge/Chronomètre/Minuteur/Compte à rebours séparés, supprimés depuis) est converti à la lecture : Temps est installée/activée si le Minuteur ou le Chronomètre l'était. |

## Section PLUG

```
0   u16 nbPlugins (8 au maximum lus)
2   u16 réservé (0)
4   nbPlugins x 224 octets :
      0   id[16]        identifiant ASCII unique (ex. "flappy"), complété de 0
      16  nom[24]       UTF-8, complété de 0 (affiché sous la tuile)
      40  desc[40]      UTF-8, complété de 0
      80  u32 teinte    0xRRGGBB de la tuile
      84  u32 décalage  du code (depuis le début de la section PLUG)
      88  u32 taille    du code
      92  u32 options   (0)
      96  icône[128]    32x32 pixels, 1 bit par pixel, ligne par ligne,
                        bit de poids fort = pixel de gauche (blanc sur la tuile)
puis les codes (bytecode LiteScript, commence par "LSB1"), alignés sur 4.
```

Le bytecode est produit par le compilateur LiteScript (`web/js/litescript/`)
et exécuté par la machine virtuelle de LiteWorks (`src/script/`) ; son format
est décrit dans `docs/litescript.md`.
