# Bibliothèque LiteWorks

Contenu proposé par le site (`web/`), **non installé de base** : l'installation
par défaut (`make run`) ne prend que `themes/`.

```
library/
  themes/
    _a-importer/      déposer ici des images : chacune devient un thème
                      (originaux conservés tels quels, jamais publiés)
    <identifiant>/    un thème : theme.ini + fond.jpg (même format que themes/)
```

## Ajouter des images

1. Copier les images (jpg, png, webp…) dans `library/themes/_a-importer/`.
   Le nom du fichier donne le nom du thème (`spy-family.jpg` → « Spy Family »).
2. `node scripts/import-themes.js` : crée un dossier de thème par image, avec
   des couleurs choisies automatiquement d'après l'image.
   - L'image est **recadrée en 4:3 et réduite en 640x480** (2x l'écran de la
     calculatrice : aperçus nets sur le site ; `pack-themes.js` la ramène en
     320x240), enregistrée en `fond.jpg` (JPEG progressif, qualité 82, sans
     métadonnées : 45-95 Ko).
   - Cadrage : position choisie à la main pour les images connues (table
     `CADRAGE` du script : 0 = à gauche, 0,5 = au centre, 1 = à droite), sinon
     automatique (zone la plus riche en couleurs et en détails, avec une
     préférence pour le centre). Vérifier que les personnages restent visibles.
   - `--images` refait seulement les images (theme.ini gardé) ; `--force` refait
     tout (les couleurs ajustées à la main sont perdues).
3. Ajuster les couleurs dans `theme.ini` (ou sur le site), compléter les
   crédits (clés ci-dessous) puis retirer `personnel = oui`.
4. Vérifier sur le simulateur : `bash scripts/library-themes-test.sh` applique
   chaque thème et capture l'accueil (`output/library-test/planche.png`) ;
   avec `LW_LIB_SETTINGS=1`, capture aussi la liste des Paramètres (lisibilité
   du texte sur le verre).

## Clés en plus de celles de `themes/README.md`

| Clé | Rôle |
|---|---|
| `auteur` | crédit du thème affiché sur le site |
| `description` | texte court sur le site |
| `oeuvre` | titre officiel de l'œuvre dont vient l'image (titre français de TMDB) |
| `annee` | année de sortie (1re diffusion) |
| `studio` | studio d'animation / de production (si connu) |
| `source` | origine des informations et de l'image (`TMDB`) |
| `lien` | page de l'œuvre : `https://www.themoviedb.org/tv/<id>` ou `/movie/<id>` |
| `personnel = oui` | image sous droits sans crédits : usage personnel uniquement, jamais publiée |

## Crédits et droits

Les images des animés proviennent de TMDB (themoviedb.org). Elles restent la
propriété de leurs ayants droit (auteurs, studios, éditeurs et diffuseurs) :
elles sont proposées comme fonds d'écran non commerciaux, avec le crédit de
l'œuvre (`oeuvre`, `annee`, `studio`, `lien`). Sur demande d'un ayant droit,
le thème concerné est retiré.

Ce produit utilise des informations de TMDB, sans être approuvé ni certifié
par TMDB.
