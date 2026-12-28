# Thèmes perso LiteWorks

Un thème = un dossier ici, avec un `theme.ini` et (facultatif) une image.

```
themes/
  mon-theme/
    theme.ini
    fond.png        (jpg, png, webp… : recadrée et convertie en 320x240)
```

Puis `make themes` (ou directement `make run-sim` / `make run`, qui le font).
16 images au maximum, 16 thèmes au total (intégrés compris). Les images sont
compressées (BC1, 37,5 Ko chacune, voir `docs/format-donnees.md`).

## Clés de `theme.ini`

| Clé | Valeur | Rôle |
|---|---|---|
| `nom` | texte (19 octets max) | nom affiché |
| `image` | nom de fichier | fond d'écran |
| `par_defaut` | oui / non | thème appliqué au lancement |
| `voile` | 0-100 | % du dégradé posé sur l'image (0 = image brute) |
| `fond_haut`, `fond_bas` | `#RRGGBB` | dégradé (fond, ou voile sur l'image) |
| `accent` | `#RRGGBB` | couleur d'accent |
| `surface` | `#RRGGBB` | panneaux |
| `texte`, `texte_secondaire` | `#RRGGBB` | textes |
| `flou` | 0-8 | flou du verre dépoli |
| `verre_opacite` | 0-100 | opacité de la teinte du verre |
| `verre_teinte` | `#RRGGBB` | teinte du verre |
| `arrondi` | 0-24 | arrondi des panneaux (px) |
| `police` | pixel / lisse / points | police de l'interface |
| `ombre` | oui / non | ombre portée sous le texte |
| `halos` | oui / non | halos décoratifs |

Dans l'app **Thèmes**, « → » ouvre l'éditeur, où tout se règle en direct, et
« Exporter en .ini » affiche le fichier à recopier ici. Les modifications
faites sur la calculatrice ne survivent pas à la fermeture de l'app : l'API
des apps externes ne permet pas d'écrire de fichier.
