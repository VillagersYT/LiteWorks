# Fichiers `.liteworks` : partager un thème ou une extension

Un fichier `.liteworks` contient **tout** ce qu'il faut pour un thème ou une
extension (plugin LiteScript) : on l'envoie, l'autre personne l'importe sur le
site (Bibliothèque, Créer un thème ou Mes plugins : bouton d'import ou
glisser-déposer) et l'élément arrive dans « Mes créations » / « Mes plugins ».

C'est une **archive ZIP ordinaire** renommée : n'importe quel outil de
décompression l'ouvre (renommer en `.zip` si l'outil se fie à l'extension).

Code : `web/js/lib/liteworks-file.js` (lecture, écriture, validation ; Node et
navigateur). Ligne de commande : `scripts/liteworks-file.js`. Tests :
`scripts/web-test.js` (partie 5).

## Archive

- ZIP classique (PKZIP 2.0) : en-têtes locaux, répertoire central, fin de
  répertoire ; pas de ZIP64, pas de chiffrement.
- Écriture : fichiers **stockés** (méthode 0, sans compression : les images
  sont déjà compressées), noms en UTF-8 (bit 11), CRC-32 vérifié à la lecture.
- Lecture : méthode 0 et aussi 8 (deflate), pour accepter une archive refaite
  avec un autre outil. Si tout est rangé dans un unique dossier racine (zip
  d'un dossier), ce dossier est ignoré.
- Noms interdits : chemin absolu, `..`, `\`, lettre de lecteur.

## `liteworks.json` (manifeste, obligatoire, à la racine)

```json
{
  "format": 1,
  "type": "theme",
  "id": "your-name",
  "nom": "Your Name",
  "description": "Your Name.",
  "auteur": "Camille",
  "version": "1.0",
  "credits": {
    "oeuvre": "Your Name.",
    "annee": "2016",
    "studio": "CoMix Wave Films",
    "source": "TMDB",
    "lien": "https://www.themoviedb.org/movie/372058"
  },
  "personnel": true,
  "theme": "theme.ini",
  "image": "fond.jpg"
}
```

| Champ | Obligatoire | Rôle |
|---|---|---|
| `format` | oui | `1`. Un lecteur refuse un format qu'il ne connaît pas. |
| `type` | oui | `"theme"`, `"extension"` ou `"pack"` |
| `nom` | oui | nom affiché (60 caractères au plus ; le thème lui-même est limité à 19 octets par `theme.ini`, le plugin à 23) |
| `id` | non | identifiant : minuscules, chiffres, `-`, `_`, `.` (40 au plus ; 15 pour une extension, comme la section PLUG) |
| `description`, `auteur`, `version` | non | textes |
| `credits` | non | crédits de l'image (thème) : `oeuvre`, `annee`, `studio`, `source`, `lien` — mêmes clés que `theme.ini` |
| `personnel` | non | `true` : image protégée, usage personnel uniquement (badge sur le site) |
| `theme` | thème | nom du fichier ini (toujours `theme.ini`) |
| `image` | non | nom du fichier image (doit correspondre à `image =` dans `theme.ini`) |
| `couleur` | non | extension : teinte de la tuile (`#RRGGBB`, copie de l'en-tête) |
| `plugin` | extension | nom du fichier source (toujours `plugin.lsc`) |
| `contenu` | pack | liste des dossiers des éléments |

Un champ inconnu est ignoré. **En cas de désaccord, les fichiers font foi** :
`theme.ini` pour le thème, l'en-tête de `plugin.lsc` pour l'extension ; le
manifeste en est une copie pour l'affichage.

## Thème (`type: "theme"`)

```
liteworks.json
theme.ini        clés de themes/README.md (+ auteur, description, oeuvre,
                 annee, studio, source, lien, personnel : library/README.md)
fond.jpg         l'image d'origine (PNG, JPEG, WebP, GIF ou BMP), facultative
```

- Thème de la bibliothèque (`web/dist/library/<id>.liteworks`, fait par
  `scripts/build-web.js`) : `theme.ini` et image **tels quels** depuis
  `library/themes/<id>/`. Décompresser l'archive dans `themes/` donne donc
  exactement le même thème (la section THEM produite par `pack-themes.js` est
  identique au bit près — vérifié par `web-test.js`).
- Thème exporté depuis « Créer un thème » : l'image est la zone recadrée,
  320x240 en PNG (sans perte : réimportée, elle redonne les mêmes pixels).
- À l'import sur le site, une image d'une autre taille est recadrée au centre
  (modifiable ensuite dans le créateur).

## Extension (`type: "extension"`)

```
liteworks.json
plugin.lsc       source LiteScript avec son en-tête (# nom, # description,
                 # couleur, # id, # auteur, # version, # icone + dessin 32x32)
```

L'icône est dans l'en-tête de `plugin.lsc` (docs/litescript.md) : pas de
fichier séparé. À l'import, le site vérifie que le plugin compile.

## Pack (`type: "pack"`)

Plusieurs éléments, chacun dans son dossier avec son propre `liteworks.json` :

```
liteworks.json            { "format": 1, "type": "pack", "nom": "…",
                            "contenu": ["themes/arcane", "extensions/balles"] }
themes/arcane/liteworks.json, theme.ini, fond.jpg
extensions/balles/liteworks.json, plugin.lsc
```

32 éléments au plus ; un pack ne contient pas de pack.

## Limites (lecture)

| | Maximum |
|---|---|
| fichier `.liteworks` | 16 Mo |
| fichiers dans l'archive | 200 |
| `liteworks.json`, `theme.ini` | 16 Ko |
| image | 8 Mo |
| `plugin.lsc` | 128 Ko |

## Ligne de commande

```
node scripts/liteworks-file.js pack themes/apothicaire apothicaire.liteworks
node scripts/liteworks-file.js pack plugins/mon-plugin mon-plugin.liteworks   (dossier avec un .lsc)
node scripts/liteworks-file.js pack mon-pack/ pack.liteworks                  (sous-dossiers -> pack)
node scripts/liteworks-file.js unpack apothicaire.liteworks themes/apothicaire
node scripts/liteworks-file.js info pack.liteworks
```

Un `liteworks.json` placé dans le dossier source complète le manifeste
(auteur, version…). `unpack` et `info` vérifient le fichier (et compilent les
plugins) avant d'extraire.
