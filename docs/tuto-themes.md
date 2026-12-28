# Créer son propre thème

Ce tutoriel apprend à fabriquer un thème LiteWorks complet : un fond d'écran, des
couleurs, le verre dépoli, la police, puis à l'essayer et à le mettre sur la
calculatrice.

Un thème change toute l'apparence de LiteWorks : le fond d'écran, la couleur
d'accent, les panneaux, le texte, le flou du verre dépoli, la police. Tout tient
dans un petit dossier avec un fichier texte et (si tu veux) une image.

La liste de référence des clés est dans [themes/README.md](../themes/README.md).
Ici on construit un thème pas à pas.

---

## 1. Le dossier d'un thème

Un thème = un dossier dans `themes/`, avec un `theme.ini` et, facultativement,
une image de fond :

```
themes/
  mon-theme/
    theme.ini
    fond.jpg        (jpg, png, webp… : recadrée et convertie en 320x240)
```

L'image peut être de n'importe quelle taille et n'importe quel format courant :
elle est recadrée et convertie automatiquement en 320 x 240. Tu peux aussi faire
un thème **sans image**, juste avec un dégradé de couleurs (voir plus bas).

Quelques plafonds : 16 images et 16 thèmes au total (les thèmes intégrés
comptent dedans).

---

## 2. Un premier theme.ini minimal

Crée `themes/mon-theme/theme.ini`. Le strict minimum, c'est un nom et quelques
couleurs :

```ini
nom = Mon thème

accent = #22C55E
surface = #1E293B
texte = #FFFFFF
texte_secondaire = #94A3B8

fond_haut = #0F172A
fond_bas = #1E293B
```

Ça te donne déjà un thème complet, **sans image** : le fond est un dégradé
vertical qui va de `fond_haut` (en haut) à `fond_bas` (en bas). `accent` est la
couleur mise en avant (sélection, titres), `surface` la couleur des panneaux, et
les deux `texte` servent au texte principal et au texte secondaire (plus discret).

Les couleurs sont toujours en `#RRGGBB`.

---

## 3. Ajouter une image de fond

Dépose une image dans le dossier et pointe-la :

```ini
nom = Mon thème
image = fond.jpg
```

Dès qu'il y a une `image`, le dégradé `fond_haut` / `fond_bas` ne sert plus de
fond : il devient un **voile** posé par-dessus l'image, dont tu règles
l'intensité avec `voile` (0 à 100) :

```ini
image = fond.jpg
voile = 20
fond_haut = #0F172A
fond_bas = #1E293B
```

`voile = 0` laisse l'image brute ; `voile = 20` pose un léger voile sombre pour
que le texte reste lisible par-dessus. C'est presque toujours utile : une photo
chargée rend le texte illisible sans un peu de voile.

---

## 4. Le verre dépoli

C'est la signature visuelle de LiteWorks : les panneaux sont du « verre » qui
floute le fond derrière eux. Tu le règles avec quatre clés :

```ini
flou = 4            # force du flou (0 à 8)
verre_opacite = 45  # opacité de la teinte posée sur le verre (0 à 100 %)
verre_teinte = #0F172A  # couleur de cette teinte
arrondi = 14        # arrondi des coins des panneaux, en pixels (0 à 24)
```

En pratique : `flou` plus élevé = fond plus laiteux derrière les panneaux ;
`verre_teinte` + `verre_opacite` colorent le verre (une teinte proche de ton fond
donne un rendu naturel) ; `arrondi` adoucit les coins.

---

## 5. La police et les finitions

```ini
police = lisse      # pixel | lisse | points
ombre = oui         # ombre portée sous le texte (lisibilité sur une image)
halos = non         # halos décoratifs en fond
```

Trois polices : `pixel` (rétro, nette), `lisse` (arrondie, moderne), `points`
(pointillée). Sur un fond image chargé, mets `ombre = oui` : le texte se détache
nettement. `halos` ajoute des halos décoratifs derrière l'interface.

---

## 6. Le thème appliqué au démarrage

Une clé `par_defaut = oui` désigne le thème chargé au lancement de LiteWorks.
Mets-la sur **un seul** thème.

```ini
par_defaut = oui
```

---

## 7. Exemple complet

Voici un thème réel et terminé (c'est le thème « Apothicaire » fourni avec
LiteWorks). Il combine image, voile, verre teinté et police lisse :

```ini
# Thème LiteWorks : Les Carnets de l'apothicaire
nom = Apothicaire
image = fond.jpg
par_defaut = oui

# Voile du dégradé posé sur l'image (0 = image brute)
voile = 18
fond_haut = #1A0508
fond_bas = #2A0A10

# Couleurs de l'interface
accent = #7EE0A1
surface = #3A1218
texte = #FFFFFF
texte_secondaire = #F6DCC4

# Verre dépoli : flou (0-8), opacité de la teinte (%), teinte, arrondi (px)
flou = 4
verre_opacite = 45
verre_teinte = #2A0C10
arrondi = 14

# Texte : pixel | lisse | points ; ombre portée pour la lisibilité sur l'image
police = lisse
ombre = oui
halos = non
```

Tout ce qui commence par `#` est un commentaire, ignoré. Tu peux t'en servir pour
t'y retrouver.

---

## 8. Construire et tester

### Dans le simulateur PC

Le plus rapide. Le simulateur empaquette les thèmes tout seul :

```bash
make run-sim
```

Ton thème apparaît dans l'app Thèmes (et au démarrage s'il est `par_defaut`). Tu
ajustes les couleurs dans le `.ini`, tu relances, tu compares. C'est la boucle de
travail la plus confortable.

### Juste empaqueter

Si tu veux seulement produire le fichier de données sans lancer le simulateur :

```bash
make themes
```

Ça génère `output/themes.bin`, qui contient tous les thèmes du dossier `themes/`.

---

## 9. Régler le thème depuis la calculatrice

LiteWorks a un **éditeur de thème intégré** : dans l'app Thèmes, « → » ouvre
l'éditeur et tu règles tout en direct (couleurs, flou, voile, police) en voyant
le résultat immédiatement. C'est pratique pour trouver les bons réglages à l'œil.

Attention : les modifications faites sur la calculatrice **ne sont pas gardées**
après la fermeture de l'app — l'API des apps externes ne permet pas d'écrire de
fichier. Mais l'éditeur propose « Exporter en .ini » : il t'affiche le fichier
`theme.ini` correspondant à tes réglages, que tu recopies dans
`themes/mon-theme/theme.ini` sur le PC pour le rendre permanent.

Donc la bonne méthode : tu règles à l'œil sur la calculatrice, tu exportes, tu
colles le `.ini` dans le projet, et tu reconstruis.

---

## 10. Mettre le thème sur la calculatrice

Les thèmes vivent dans les **données externes** de LiteWorks (`themes.bin`). Pour
installer un nouveau thème, il faut reconstruire ce fichier et réinstaller l'app
avec — exactement comme pour l'installation normale
(voir [INSTALLATION.md](INSTALLATION.md)) :

```bash
make themes
```

puis, calculatrice branchée, depuis Windows :

```bash
npx --yes -- nwlink@1.0.0 install-nwa --external-data output\themes.bin output\device\liteworks.nwa
```

Tu peux aussi passer par le site local (`node scripts/build-web.js` puis
`node scripts/serve-web.js`, sur `http://localhost:8080`), qui a un créateur de
thème visuel et prépare l'installation pour toi.

---

## Importer des images en lot

Si tu as plusieurs images et que tu veux des thèmes générés automatiquement
(avec des couleurs déduites de l'image), dépose-les dans
`library/themes/_a-importer/` puis lance :

```bash
node scripts/import-themes.js
```

Il crée un dossier de thème par image, avec une palette de couleurs déjà réglée.
Tu n'as plus qu'à retoucher les `.ini` si besoin.

---

## Une note sur les images

Fais attention aux **droits** des images que tu utilises. Un fond tiré d'un
animé, d'un film ou d'un jeu est une œuvre protégée : c'est bien pour ton usage
personnel, mais ne distribue pas un thème qui la contient. Pour un thème que tu
comptes partager, prends une image libre de droits (ou la tienne), ou reste sur
un simple dégradé de couleurs — qui rend déjà très bien.
