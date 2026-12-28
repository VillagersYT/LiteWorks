# LiteScript — écrire des plugins pour LiteWorks

LiteScript est le langage des plugins de LiteWorks : de petits jeux et outils
qui apparaissent sur l'accueil comme les apps intégrées. Il ressemble à
Python (indentation, `def`, `if`, `for i in range(...)`, listes...), en plus
petit. Le site compile le programme en **bytecode** (dans le navigateur) ; ce
bytecode est ajouté aux données externes de LiteWorks (section `PLUG`, voir
[format-donnees.md](format-donnees.md)) et exécuté par une machine virtuelle
protégée : un plugin défectueux ne peut ni planter ni bloquer la calculatrice,
il affiche un écran « Erreur dans le plugin » avec le message et la ligne.

## Premier plugin

```python
# Bonjour : un disque qui respire et un compteur.
t = 0
appuis = 0

def update(dt):
    global t, appuis
    t += dt
    if key_pressed(OK):
        appuis += 1
    background()
    circle(160, 90, 20 + 5 * sin(t / 300), ACCENT)
    text_center("Bonjour !", 160, 130, 3, TEXT)
    text_center("OK pressé " + str(appuis) + " fois", 160, 170)
```

D'autres exemples complets sont dans `plugins/exemples/` : `bonjour.lsc`,
`casse-briques.lsc` (jeu), `de.lsc` (outil), `balles.lsc` (physique, listes).

## Structure d'un plugin

1. À l'ouverture, le **programme principal** (le code hors des `def`)
   s'exécute une fois : c'est l'initialisation.
2. Ensuite, si le plugin définit `def update(dt):`, LiteWorks l'appelle à
   chaque image (environ 60 fois par seconde). `dt` est le temps écoulé depuis
   l'image précédente, en millisecondes (entier). `def update():` sans
   paramètre est aussi accepté.
3. La touche **Retour** quitte le plugin. Pour la gérer soi-même (pause,
   menu...), définir `def on_back():` : elle est appelée à chaque appui sur
   Retour, avant `update` ; si elle renvoie `True`, le plugin reste ouvert,
   sinon il se ferme.
4. `exit()` ferme le plugin depuis n'importe où.
5. **HOME** ramène toujours à l'accueil (géré par LiteWorks).

Le plugin repart de zéro à chaque ouverture (variables réinitialisées) ; pour
garder des valeurs (record, réglages), voir [Sauvegarde](#sauvegarde).

## Le langage

### Valeurs

| Type | Exemples | Remarques |
|---|---|---|
| entier | `42`, `-7`, `0xFF8800`, `0b101`, `1_000` | 32 bits ; un dépassement « boucle » (2147483647 + 1 = -2147483648) |
| décimal | `3.14`, `.5`, `1e-3` | flottant 32 bits (environ 7 chiffres significatifs) |
| booléen | `True`, `False` | se comporte comme 1 et 0 dans les calculs |
| rien | `None` | valeur de retour d'une fonction sans `return` |
| texte | `"abc"`, `'été'` | immuable ; échappements `\n \t \\ \' \" \xHH` |
| liste | `[1, "a", [2, 3]]` | modifiable, 1024 éléments au maximum |

Est considéré comme **faux** : `0`, `0.0`, `False`, `None`, `""` et `[]`.

### Variables et portée

- Une variable naît à sa première affectation (`x = 3`). La lire avant
  produit une erreur.
- Les variables affectées **au niveau principal** sont **globales**.
- Dans une fonction, une variable affectée est **locale**, sauf si elle est
  déclarée `global` dans cette fonction (comme en Python). Une fonction peut
  toujours **lire** une globale sans la déclarer.

```python
score = 0
def marquer(points):
    global score        # sans cette ligne, score serait une nouvelle locale
    score += points
```

- Affectation simple `a = 1`, en chaîne `a = b = 0`, d'un élément `l[i] = v`,
  et composée : `+= -= *= /= //= %= **= &= |= ^= <<= >>=`.
- Les noms des fonctions intégrées et des constantes (`rect`, `LEFT`...) sont
  réservés.

### Opérateurs (du moins au plus prioritaire)

| Opérateurs | Sens |
|---|---|
| `a if c else b` | expression conditionnelle |
| `or`, `and`, `not` | logique (`or` / `and` renvoient l'une des deux valeurs, comme en Python) |
| `== != < <= > >=` | comparaisons (nombres, ou textes par ordre alphabétique). Pas de chaînage `a < b < c` |
| `\|`, `^`, `&`, `<< >>` | opérations sur les bits (entiers) |
| `+ -` | addition, soustraction ; `+` met aussi bout à bout deux textes ou deux listes |
| `* / // %` | `/` donne toujours un décimal ; `//` et `%` arrondissent vers le bas (`-7 // 2 == -4`, `-7 % 3 == 2`) ; `texte * n` et `liste * n` répètent |
| `-x`, `+x`, `~x` | opposé, identité, complément bit à bit |
| `**` | puissance (associative à droite, `-2 ** 2 == -4`) ; entier ** entier positif = entier |

Un nombre ne s'ajoute pas à un texte : écrire `"Score : " + str(score)`.

`==` compare les textes par contenu et les listes par **identité** (la même
liste). Une division (ou un modulo) par zéro est une erreur.

### Contrôle

```python
if x < 0:
    signe = -1
elif x == 0:
    signe = 0
else:
    signe = 1

while vies > 0:
    ...
    if fini:
        break          # sort de la boucle
    continue           # passe au tour suivant

for i in range(10):          # 0 à 9
    ...
for i in range(2, 20, 3):    # 2, 5, 8 ... 17 ; le pas peut être négatif
    ...
for element in ma_liste:     # aussi sur un texte, caractère par caractère
    ...
```

`range(fin)`, `range(début, fin)`, `range(début, fin, pas)` : entiers
uniquement, pas non nul, et seulement dans un `for`. Modifier la variable de
boucle dans le corps n'influe pas sur les tours suivants. Un bloc peut tenir
sur la ligne : `if x > 3: x = 3`. `pass` est une instruction vide.

L'indentation se fait avec des espaces (une tabulation compte pour 4
espaces). Une expression entre parenthèses ou crochets peut s'étendre sur
plusieurs lignes ; `\` en fin de ligne continue aussi la ligne.

### Fonctions

```python
def distance(x1, y1, x2, y2):
    dx = x2 - x1
    dy = y2 - y1
    return sqrt(dx * dx + dy * dy)
```

- Nombre fixe de paramètres (pas de valeurs par défaut ni d'arguments nommés),
  16 au maximum.
- Récursion autorisée (40 appels imbriqués au maximum).
- Les fonctions se définissent au niveau principal (pas de fonction dans une
  fonction) et peuvent être appelées avant leur définition dans le fichier.
- Une fonction n'est pas une valeur : on ne peut que l'appeler.

### Textes

`len(t)`, `t[i]` (un caractère, indices négatifs acceptés : `t[-1]` est le
dernier), `t1 + t2`, `t * 3`, `str(x)`, `int("42")`, comparaisons.
Les textes sont en UTF-8 et `len` / `t[i]` comptent en **octets** : un
caractère accentué en compte deux. La police de LiteWorks affiche les
lettres accentuées françaises et quelques symboles (`← → ↑ ↓ ·`).

### Listes

```python
l = [3, 1, 2]
l.append(5)          # ajoute à la fin
dernier = l.pop()    # retire et renvoie le dernier
premier = l.pop(0)   # retire et renvoie l'élément 0
l[0] = 7
n = len(l)
grille = [0] * (10 * 20)          # liste de 200 zéros
ligne = grille[y * 10 + x]
murs = [[0, 0], [1, 5]]           # listes imbriquées
```

Une liste est partagée, pas copiée : `b = a` puis `b.append(1)` modifie aussi
`a`. Pour une grille à deux dimensions, préférez une seule liste indexée par
`y * largeur + x` (plus économe en mémoire).

### Ce qui n'existe pas

Classes, dictionnaires, tuples, tranches `l[a:b]`, compréhensions de listes,
`import`, `try/except`, `lambda`, `print` (rien ne s'affiche sans dessin).
Le compilateur le signale avec un message clair.

## Dessin

L'écran fait **320 x 240** pixels (`WIDTH`, `HEIGHT`), origine en haut à
gauche. Les coordonnées peuvent être décimales (dessin au quart de pixel, pour
des animations fluides) ; les formes sont lissées et découpées au bord de
l'écran.

Le plugin ne dessine pas directement : chaque fonction de dessin ajoute une
commande à une **liste d'affichage**, rejouée par LiteWorks à l'écran.

- La **première** fonction de dessin appelée pendant une image (initialisation
  ou `update`) efface la liste précédente : on redessine **toute** l'image à
  chaque fois, du fond vers le premier plan.
- Si une image ne dessine rien, l'image précédente reste affichée.
- LiteWorks ne renvoie l'image à l'écran que si elle a changé : redessiner la
  même chose à chaque image ne coûte presque rien en batterie.
- Si l'image ne commence pas par `clear` ou `background`, le fond du thème
  est dessiné dessous.
- 192 commandes et 768 octets de texte par image au maximum.

| Fonction | Dessine |
|---|---|
| `clear(couleur)` | tout l'écran d'une couleur |
| `background()` | le fond du thème (image ou dégradé) |
| `glass(x, y, l, h)` / `glass(x, y, l, h, rayon)` | un panneau de verre dépoli du thème (arrondi du thème par défaut) |
| `rect(x, y, l, h, couleur)` | un rectangle plein |
| `round_rect(x, y, l, h, rayon, couleur)` | un rectangle arrondi |
| `circle(x, y, rayon, couleur)` | un disque de centre (x, y) |
| `ring(x, y, rayon, épaisseur, couleur)` | un cercle (anneau) |
| `line(x1, y1, x2, y2, épaisseur, couleur)` | un trait à bouts ronds |
| `text(t, x, y)` / `text(t, x, y, taille)` / `text(t, x, y, taille, couleur)` | du texte, coin haut gauche en (x, y) ; taille 1 à 8 (1 = 8 pixels de haut), couleur `TEXT` par défaut ; `t` peut être un nombre |
| `text_center(t, x, y, ...)` | pareil, centré horizontalement sur x |
| `text_width(t)` / `text_width(t, taille)` | (ne dessine pas) largeur en pixels |

Le texte utilise le style de police du thème. Un texte est limité à 127
octets par commande.

### Couleurs

Une couleur est un entier `0xRRGGBB` : `rgb(r, g, b)` (composantes 0 à 255)
ou directement `0xFF8800`.

- Couleurs du **thème** de l'utilisateur : `ACCENT`, `TEXT`, `TEXT_DIM`,
  `SURFACE`.
- Couleurs nommées : `WHITE`, `BLACK`, `GRAY`, `RED`, `ORANGE`, `YELLOW`,
  `GREEN`, `CYAN`, `BLUE`, `PURPLE`, `PINK`.

L'écran affiche 65 536 couleurs (RGB565) : les nuances très proches se
confondent.

## Clavier

- `key_pressed(touche)` : vrai si la touche **vient** d'être appuyée (une fois
  par appui ; les flèches se répètent quand on les maintient).
- `key_down(touche)` : vrai tant que la touche est enfoncée.

| Constante | Touche | Constante | Touche |
|---|---|---|---|
| `LEFT RIGHT UP DOWN` | flèches | `OK`, `EXE`, `BACK` | OK, EXE, Retour |
| `K0` ... `K9` | chiffres | `K_DOT`, `K_EE`, `K_ANS` | `.`, `×10ˣ`, Ans |
| `K_PLUS`, `K_MINUS`, `K_TIMES`, `K_DIVIDE` | `+ - × ÷` | `K_LPAREN`, `K_RPAREN` | parenthèses |
| `K_BACKSPACE` | Suppr | `K_SHIFT`, `K_ALPHA` | shift, alpha |
| `K_XNT`, `K_VAR`, `K_TOOLBOX` | x,n,t / var / boîte à outils | `K_EXP`, `K_LN`, `K_LOG` | eˣ, ln, log |
| `K_I`, `K_COMMA`, `K_POWER` | i, virgule, xʸ | `K_SIN`, `K_COS`, `K_TAN` | sin, cos, tan |
| `K_PI`, `K_SQRT`, `K_SQUARE` | π, √, x² | | |

HOME et ON/OFF restent gérées par LiteWorks.

## Fonctions intégrées

| Fonction | Résultat |
|---|---|
| `len(x)` | longueur d'un texte (octets) ou d'une liste |
| `str(x)` | texte d'une valeur (`str(1.5) == "1.5"`, `str(True) == "True"`) |
| `int(x)` | entier : décimal tronqué vers zéro, ou texte lu (`int("-12")`) |
| `float(x)` | décimal |
| `abs(x)`, `min(a, b, ...)`, `max(a, b, ...)` | `min` / `max` acceptent aussi une liste : `max(scores)` |
| `round(x)`, `floor(x)` | entier le plus proche (moitiés loin de zéro) / partie entière inférieure |
| `sqrt(x)`, `sin(a)`, `cos(a)`, `atan2(y, x)` | angles en radians ; précision d'environ 0,001 pour sin / cos |
| `PI` | 3.14159... |
| `random(a, b)` | entier au hasard de a à b **inclus** |
| `random()` | décimal au hasard dans [0, 1[ |
| `millis()` | compteur en millisecondes (pour mesurer des durées) |
| `rgb(r, g, b)` | couleur |
| `store_get(i)`, `store_set(i, v)` | sauvegarde, voir ci-dessous |
| `exit()` | ferme le plugin |
| `liste.append(x)`, `liste.pop()`, `liste.pop(i)` | voir Listes |

## Sauvegarde

Chaque plugin dispose de **8 cases entières** (numéros 0 à 7) conservées par
LiteWorks, même après extinction : `store_get(i)` (0 si jamais écrite) et
`store_set(i, v)` (entier uniquement). Exemple : un record.

```python
record = store_get(0)
...
if score > record:
    record = score
    store_set(0, record)
```

## Limites et erreurs

| Limite | Valeur |
|---|---|
| Instructions par appel de `update` (ou `on_back`) | 20 000 |
| Instructions pour l'initialisation | 200 000 |
| Mémoire pour les textes et listes | 5 Ko (place libérée automatiquement) |
| Pile de calcul (paramètres, locales, calculs en cours) | 160 valeurs |
| Appels imbriqués | 40 |
| Variables globales | 128 ; locales par fonction : 64 |
| Liste | 1024 éléments ; liste écrite `[...]` : 255 |
| Texte | 4000 octets |
| Bytecode | 64 Ko |

Une liste de `n` éléments occupe environ `8 x n` octets.

Les erreurs de **syntaxe** sont signalées par le compilateur (ligne, colonne,
message), avant l'installation. Les erreurs à **l'exécution** affichent
l'écran « Erreur dans le plugin » avec le message et la ligne ; Retour ramène
à l'accueil. Exemples : « Division par zéro. », « Indice 5 hors de la liste
(taille 3). », « Opération « + » impossible entre texte et entier (utilisez
str()). », « Le plugin met trop de temps (boucle sans fin ?) », « Mémoire du
plugin épuisée », « Trop d'appels imbriqués (récursion sans fin ?) »,
« « score » est utilisé avant d'avoir une valeur. ».

## Outils

- Compilateur (navigateur et Node) : `web/js/litescript/compiler.js`,
  `LiteScript.compile(source) -> { ok, bytecode, errors: [{ line, column, message }] }`,
  `LiteScript.version`.
- En ligne de commande : `node scripts/lsc.js plugin.lsc [sortie.lsb]`.
- Essai dans le simulateur sans le site :
  `node scripts/pack-plugins.js output/plugins.bin output/themes.bin plugins/exemples/*.lsc`
  puis `LW_THEMES=output/plugins.bin make run-sim`. `pack-plugins.js` lit
  dans l'en-tête de chaque fichier :

  ```python
  # nom : Casse-briques              (24 octets au plus, sous la tuile)
  # description : Cassez tout !      (40 octets au plus)
  # couleur : #F97316                (teinte de la tuile)
  # id : casse-briques               (facultatif, sinon le nom du fichier)
  # icone :                          (dessin 32x32 au plus, « # » = pixel blanc ;
  #   ..####..                        un dessin plus petit est agrandi et centré)
  #   .#....#.
  ```
- Tests : `node scripts/litescript-test.js` (compilateur) ;
  `bash scripts/litescript-vm-test.sh` (compilateur + machine virtuelle via le
  banc d'essai `scripts/lsrun.cpp`, avec les sanitizers et des bytecodes
  abîmés au hasard).

## Format du bytecode (LSB1)

Fichier produit par le compilateur, lu en place dans la flash. Entiers
petit-boutistes. Les numéros d'opcodes et de fonctions intégrées sont définis
dans `src/script/bytecode.h` et `compiler.js` (vérifiés par les tests).

### En-tête (48 octets)

```
0   "LSB1"
4   u16 version (1)            6   u16 options (0)
8   u16 nbGlobales (<= 128)    10  u16 nbFonctions (>= 1)
12  u16 nbTextes
14  u16 fonction update        (0xFFFF : aucune ; 0 ou 1 paramètre)
16  u16 fonction on_back       (0xFFFF : aucune ; 0 paramètre)
18  u16 réservé
20  u32 table des fonctions    nbFonctions x 8 : u32 début dans le code,
                               u8 nbParamètres, u8 nbLocales (paramètres
                               compris, <= 64), u16 nom (numéro de texte)
24  u32 table des textes       nbTextes x u32 : décalage (depuis le début du
                               fichier) d'un u16 longueur suivi des octets UTF-8
28  u32 noms des globales      nbGlobales x u16 : numéro de texte (vide pour
                               les variables cachées des boucles for)
32  u32 code                   36  u32 taille du code
40  u32 table des lignes       44  u32 nb d'entrées : [u16 position dans le
                               code, u16 ligne], par position croissante
```

Sections alignées sur 4 octets. La fonction 0 est le programme principal ;
les fonctions sont placées l'une après l'autre dans le code.

### Machine à pile

Valeurs : rien, booléen, entier, décimal, texte (constant ou dans le tas),
liste. Chaque appel de fonction réserve ses locales (paramètres d'abord) sur
la pile. Les variables cachées des `for` (compteur, fin, pas / indice) sont
des locales, ou des globales au niveau principal.

| N° | Opcode | Opérandes | Effet |
|---|---|---|---|
| 1-3 | `PUSH_NONE`, `PUSH_TRUE`, `PUSH_FALSE` | | empile |
| 4 | `PUSH_INT8` | i8 | |
| 5 | `PUSH_INT32` | i32 | |
| 6 | `PUSH_FLOAT` | f32 | |
| 7 | `PUSH_STR` | u16 texte | |
| 8, 9 | `LOAD_LOCAL`, `STORE_LOCAL` | u8 | |
| 10, 11 | `LOAD_GLOBAL`, `STORE_GLOBAL` | u8 | |
| 12, 13, 14 | `POP`, `DUP`, `DUP2` | | `DUP2` : a b -> a b a b |
| 15-21 | `ADD SUB MUL DIV FLOORDIV MOD POW` | | a b -> a op b |
| 22-27 | `EQ NE LT LE GT GE` | | -> booléen |
| 28-32 | `BAND BOR BXOR SHL SHR` | | |
| 33-35 | `NEG`, `NOT`, `BNOT` | | |
| 36 | `JUMP` | u16 cible | position absolue dans le code |
| 37 | `JUMP_IF_FALSE` | u16 | dépile |
| 38, 39 | `JUMP_IF_FALSE_OR_POP`, `JUMP_IF_TRUE_OR_POP` | u16 | `and` / `or` : saute en gardant la valeur, sinon dépile |
| 40 | `CALL` | u16 fonction, u8 nb d'arguments | |
| 41 | `CALL_BUILTIN` | u8 fonction intégrée, u8 nb d'arguments | |
| 42, 43 | `RETURN`, `RETURN_NONE` | | |
| 44 | `BUILD_LIST` | u8 n | n valeurs -> liste |
| 45 | `INDEX_GET` | | conteneur indice -> valeur |
| 46 | `INDEX_SET` | | conteneur indice valeur -> |
| 47 | `RANGE_TEST` | | compteur fin pas -> booléen (pas > 0 : compteur < fin ; pas < 0 : compteur > fin) |

Fonctions intégrées (`CALL_BUILTIN`), dans l'ordre à partir de 0 : `len str
int float abs min max round floor sqrt sin cos atan2 random millis rgb
key_down key_pressed clear rect round_rect circle ring line text text_center
text_width background glass store_get store_set exit append pop`, puis les
constantes de thème `ACCENT TEXT TEXT_DIM SURFACE` (0 argument). Les autres
constantes (touches, couleurs nommées, `PI`, `WIDTH`...) sont remplacées par
leur valeur à la compilation.

### Sûreté de la machine virtuelle

Au chargement : signature, version, tables et textes dans le fichier,
fonctions valides. À l'exécution, chaque instruction est vérifiée (fin du
code, numéros de locale / globale / texte / fonction, profondeur de pile,
nombre d'arguments) : un bytecode abîmé donne « Plugin abîmé (...) », jamais
un accès hors mémoire. Tout tient dans une zone statique d'environ 11,5 Ko
(pile, globales, tas compacté par un ramasse-miettes, liste d'affichage) ;
un seul plugin s'exécute à la fois.

## Console Python (sur la calculatrice)

L'app **Python** (`src/apps/python_app`) est une console interactive : chaque
entrée est compilée sur la calculatrice par le compilateur C++
(`src/script/compiler.cpp`, même langage et même bytecode que
`compiler.js`, vérifié par `bash scripts/lsc-compare-test.sh`) puis exécutée
par la machine virtuelle des plugins, en mode console.

- `>>>` : une ligne. Une expression affiche sa valeur (`1 + 2` → `3`) et la
  garde dans `_`. Variables et `def` restent jusqu'à `reset`.
- Une ligne finie par `:` (ou une parenthèse ouverte) ouvre un bloc `...`,
  indenté automatiquement (2 espaces) ; une ligne vide l'exécute.
- `clear` efface l'écran, `reset` oublie tout. Une fonction redéfinie
  remplace l'ancienne partout (même dans les fonctions qui l'appellent) ;
  une fonction peut lire une globale créée plus tard.
- Un calcul dure 3 000 000 d'instructions au plus (« Interrompu : trop
  long »), Retour l'interrompt ; mémoire des listes et textes : 5 Ko.
- Touches : alpha = lettres (deux fois : verrouillé ; shift puis alpha :
  majuscules ; alpha − = espace, alpha . = `_`, alpha 0 = `"`). Shift :
  `( ) . 0 + − × ÷ xʸ x²` donnent `[ ] : espace " _ % # < >`. `i` = `=`,
  `xʸ` = `**`, `Ans` = `_`, `×10ˣ` = `e`, √ sin cos tan eˣ ln log π
  insèrent `sqrt(` ... `log10(` `pi`. var : palette de symboles ; boîte à
  outils : catalogue de tous les outils avec leur aide ; ↑ ↓ : lignes
  précédentes ; shift ↑ ↓ : défiler.

### En plus du langage des plugins

- `print(a, b, ...)`, `x in liste`, `x not in liste` (aussi sur un texte),
  tranches `l[a:b]` (listes et textes), `range(...)` hors d'un `for` (liste).
- Les entiers qui dépassent 32 bits deviennent des décimaux
  (`2 ** 40` → `1.099512e+12`). Les décimaux restent sur 32 bits (environ 7
  chiffres, affichés avec 7 chiffres significatifs au plus, point décimal
  comme en Python) ; sin, cos, exp, log... sont calculés en double précision.
- Pas de dictionnaires, tuples, classes, `import`, `try` (comme les plugins).
  Les fonctions de dessin et de touches n'existent que dans les plugins.

### Outils (`help()`, `help(nom)`)

| Thème | Outils |
|---|---|
| Maths | `sqrt pow exp log(x) log(x, b) log10 sin cos tan asin acos atan atan2 degrees radians hypot floor ceil round(x) round(x, n) abs min max pi e tau` |
| Entiers | `gcd lcm isprime factor` (liste des facteurs) `divisors fact comb perm // %` |
| Types | `int(x) int(texte, base) float(x ou texte) str bool type bin hex oct` |
| Hasard | `random() random(a, b) randint uniform choice shuffle` |
| Listes | `len list sum sorted reversed` ; `.append .pop .insert .remove .index .count .sort .reverse` |
| Statistiques | `mean median variance stdev` (de la population, comme au lycée) |
| Textes | `upper lower` (aussi `t.upper()`) `.strip .split .join .replace .find .startswith .endswith ord chr` |
| Unités | `convert(x, "km", "mi")` : longueurs, masses, durées, vitesses, aires, volumes, énergies, pressions, angles, données, températures (`C F K`) ; `c2f f2c` |
| Console | `print help time() millis() _ clear reset` |

Les noms des outils de la console (sauf ceux communs avec les plugins :
`len str int float abs min max round floor sqrt sin cos atan2 random
millis`) peuvent être réutilisés comme noms de variables ou de fonctions.
Tests : `bash scripts/python-console-test.sh` (sessions complètes avec les
sanitizers).
