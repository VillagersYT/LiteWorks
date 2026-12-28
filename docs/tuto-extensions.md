# Créer ses propres extensions (scripts LiteScript)

Ce tutoriel apprend à écrire une extension LiteWorks de zéro, à la tester, puis à
la mettre sur la calculatrice. On part de rien et on finit avec un petit jeu
complet.

Une extension LiteWorks, c'est un programme écrit en **LiteScript** : un langage
qui ressemble beaucoup à Python, en plus petit. Ton programme apparaît sur
l'accueil comme une app normale, avec sa tuile, son icône et sa couleur. Tu peux
dessiner à l'écran, lire le clavier, animer des choses et sauvegarder un score.

Tu n'écris jamais de C++ et tu ne peux pas planter la calculatrice : un script
qui bugge affiche juste un écran « Erreur dans le plugin » avec la ligne fautive.

La doc de référence complète du langage (tous les opérateurs, toutes les
fonctions) est dans [litescript.md](litescript.md). Ici on reste sur la
pratique.

---

## Ce qu'il te faut

- **Node.js** (version 22) pour compiler le script.
- Un éditeur de texte.
- Le projet LiteWorks (pour le simulateur et les outils).

Rien d'autre. Tu écris un fichier `.lsc`, tu le compiles, tu l'essaies.

---

## 1. Le plus petit script qui tourne

Crée un fichier `mon-plugin.lsc` où tu veux, par exemple dans `plugins/`. Un
plugin fonctionne en deux temps :

- le code **hors des fonctions** s'exécute **une fois** au lancement (c'est
  l'initialisation) ;
- la fonction `update(dt)`, si tu la définis, est appelée **à chaque image**,
  environ 60 fois par seconde. `dt` est le temps écoulé depuis l'image
  précédente, en millisecondes.

Voici le minimum vital :

```python
def update(dt):
    background()
    text_center("Salut !", 160, 110, 3, TEXT)
```

`background()` dessine le fond du thème de l'utilisateur, et `text_center` écrit
un texte centré horizontalement sur `x = 160` (le milieu de l'écran, qui fait
320 x 240). La taille 3 veut dire « 3 fois la police de base ». `TEXT` est la
couleur de texte du thème courant.

À retenir sur le dessin : **tu redessines tout à chaque image**, du fond vers le
premier plan. La première fonction de dessin appelée efface l'image précédente.
Ça paraît coûteux mais LiteWorks ne renvoie à l'écran que ce qui a changé, donc
redessiner la même chose ne consomme presque rien.

---

## 2. Lire le clavier

Deux fonctions :

- `key_pressed(touche)` : vrai **une seule fois**, au moment où la touche est
  enfoncée. C'est ce que tu veux pour « valider », « sauter », « poser ».
- `key_down(touche)` : vrai **tant que** la touche reste enfoncée. Pour un
  déplacement continu.

Les noms des touches : `LEFT RIGHT UP DOWN`, `OK`, `EXE`, `BACK`, `K0`..`K9`, et
plein d'autres (voir la table dans [litescript.md](litescript.md)).

On ajoute un compteur. Remarque le `global` : dans une fonction, pour **modifier**
une variable du niveau principal, il faut la déclarer `global` (la lire seule ne
le demande pas, exactement comme en Python).

```python
appuis = 0

def update(dt):
    global appuis
    if key_pressed(OK):
        appuis += 1
    background()
    text_center("OK pressé", 160, 90, 2, TEXT)
    text_center(str(appuis) + " fois", 160, 120, 3, ACCENT)
```

Petit piège classique : on **ne colle pas** un nombre à un texte. `"x" + 5` est
une erreur ; il faut `"x" + str(5)`. Le message d'erreur te le dira, mais autant
le savoir.

La touche **Retour** ferme le plugin toute seule. Si tu veux la gérer (un menu,
une pause), définis `def on_back():` et renvoie `True` pour rester ouvert.

---

## 3. Animer

Comme `update` reçoit `dt`, tu peux faire bouger les choses en fonction du temps
plutôt que du nombre d'images (plus régulier). On fait respirer un disque :

```python
t = 0

def update(dt):
    global t
    t += dt
    background()
    r = 30 + 10 * sin(t / 300)
    circle(160, 120, r, ACCENT)
```

`sin` travaille en radians. Les coordonnées et les rayons peuvent être
**décimaux** : le dessin est lissé au quart de pixel, donc l'animation est
fluide.

Les formes à ta disposition : `rect`, `round_rect`, `circle`, `ring` (anneau),
`line`, plus `glass(x, y, l, h)` qui pose un panneau de verre dépoli du thème
(très joli pour un cadre). Les couleurs : celles du thème (`ACCENT`, `TEXT`,
`TEXT_DIM`, `SURFACE`), des couleurs nommées (`RED`, `BLUE`, `WHITE`...), ou
`rgb(r, g, b)` / `0xFF8800`.

---

## 4. Sauvegarder

Chaque plugin a **8 cases entières** (numéros 0 à 7) qui survivent à l'extinction.
`store_get(i)` lit (0 si jamais écrite), `store_set(i, v)` écrit (des entiers
seulement). Parfait pour un record :

```python
record = store_get(0)

def update(dt):
    global record
    ...
    if score > record:
        record = score
        store_set(0, record)
```

---

## 5. L'en-tête : nom, couleur, icône

Pour que ta tuile ait un nom, une couleur et une icône sur l'accueil, tu mets des
commentaires spéciaux **en haut** du fichier :

```python
# nom : Mon plugin          (24 octets max, affiché sous la tuile)
# description : À quoi ça sert  (40 octets max)
# couleur : #22C55E          (teinte de la tuile)
# id : mon-plugin            (facultatif ; sinon = nom du fichier)
# icone :
#   ................
#   .####....####.
#   .####....####.
#   ..............
#   .#..........#.
#   .##########.#.
#   ..............
```

L'icône se dessine avec des `#` (pixel allumé) et des `.` (éteint), 32 x 32 au
maximum. Un dessin plus petit est agrandi et centré. C'est du pur texte, tu peux
bricoler à la main.

---

## 6. Exemple complet : un dé à six faces

Voici un plugin réel et terminé (il est dans `plugins/exemples/de.lsc`). Il
montre tout : en-tête avec icône, listes imbriquées, fonctions, animation,
sauvegarde, et une mise en page propre. OK lance, les flèches changent le nombre
de dés.

```python
# nom : Dé
# description : Lancez 1 à 3 dés
# couleur : #22C55E

# Position des points de chaque face (-1, 0 ou 1 en x et en y).
POINTS = [
    [],
    [[0, 0]],
    [[-1, -1], [1, 1]],
    [[-1, -1], [0, 0], [1, 1]],
    [[-1, -1], [1, -1], [-1, 1], [1, 1]],
    [[-1, -1], [1, -1], [0, 0], [-1, 1], [1, 1]],
    [[-1, -1], [1, -1], [-1, 0], [1, 0], [-1, 1], [1, 1]],
]

nb = 2
valeurs = [6, 6, 6]
roule = 0        # temps restant de l'animation, en ms
prochain = 0     # prochain changement de face pendant l'animation
lancers = store_get(0)

def face(cx, cy, v, secoue):
    # Pendant le lancer, le dé tremble un peu.
    dx = random(-3, 3) if secoue else 0
    dy = random(-3, 3) if secoue else 0
    round_rect(cx - 36 + dx, cy - 36 + dy, 72, 72, 14, WHITE)
    for pt in POINTS[v]:
        circle(cx + dx + pt[0] * 20, cy + dy + pt[1] * 20, 7, rgb(30, 41, 59))

def update(dt):
    global nb, roule, prochain, lancers
    if roule <= 0:
        if key_pressed(UP) and nb < 3:
            nb += 1
        if key_pressed(DOWN) and nb > 1:
            nb -= 1
        if key_pressed(OK) or key_pressed(EXE):
            roule = 700
            prochain = 0
            lancers += 1
            store_set(0, lancers)
    else:
        roule -= dt
        prochain -= dt
        if prochain <= 0:
            prochain = 70
            for i in range(nb):
                valeurs[i] = random(1, 6)
    dessiner()

def dessiner():
    background()
    text("Dé", 18, 14, 2, TEXT)
    glass(16, 50, 288, 120)
    x0 = 160 - (nb - 1) * 48
    for i in range(nb):
        face(x0 + i * 96, 110, valeurs[i], roule > 0)
    text_center("OK : lancer   ↑ ↓ : dés", 160, 214, 1, TEXT_DIM)

dessiner()
```

Deux ou trois choses à noter en lisant ce code :

- `random(1, 6)` tire un entier de 1 à 6 **inclus**. `random()` sans argument
  donne un décimal entre 0 et 1.
- `dx = random(-3, 3) if secoue else 0` est une expression conditionnelle
  (comme Python). Pratique pour éviter un `if/else` de quatre lignes.
- `dessiner()` est appelée à la fin de `update`, **et aussi une fois tout en bas**
  du fichier : ça dessine la première image avant même le premier `update`, sinon
  l'écran resterait vide une fraction de seconde.
- L'animation (`roule`, `prochain`) est pilotée par `dt`, pas par un compteur
  d'images.

---

## 7. Compiler et tester

### Compiler

```bash
node scripts/lsc.js plugins/mon-plugin.lsc
```

S'il y a une faute de syntaxe, tu as la ligne, la colonne et le message tout de
suite, avant même d'installer quoi que ce soit.

### Essayer dans le simulateur PC

Le plus rapide pour itérer. On fabrique un paquet de données qui contient les
thèmes **et** tes plugins, puis on lance le simulateur en pointant dessus :

```bash
node scripts/pack-plugins.js output/plugins.bin output/themes.bin plugins/exemples/*.lsc
LW_THEMES=output/plugins.bin make run-sim
```

(Remplace `plugins/exemples/*.lsc` par tes propres fichiers.) Les plugins
apparaissent sur l'accueil du simulateur, activables dans Paramètres >
Extensions.

---

## 8. Mettre l'extension sur la calculatrice

Les plugins voyagent dans les **données externes** de LiteWorks (la même chose
que `themes.bin`, section `PLUG`). Pour en ajouter un sur la vraie calculatrice,
il faut reconstruire ce paquet et réinstaller l'app avec.

Le chemin le plus simple est le **site local** de LiteWorks, qui a un éditeur de
plugins, assemble le paquet et propose l'installation :

```bash
node scripts/build-web.js
node scripts/serve-web.js
```

Puis ouvre `http://localhost:8080`. Tu colles ton script dans l'éditeur, il le
compile dans le navigateur, et il te donne soit une installation directe
(WebUSB, encore expérimentale), soit la commande `nwlink` toute prête à copier.

Dans tous les cas, l'installation **remplace** l'app externe déjà présente, comme
pour une mise à jour normale (voir [INSTALLATION.md](INSTALLATION.md)).

---

## Les limites à garder en tête

LiteScript est volontairement petit. Il n'y a **pas** de classes, de
dictionnaires, de tuples, de tranches `l[a:b]`, de `import`, de `try/except`, ni
de `print` (rien ne s'affiche sans dessiner). Le compilateur te le dit
clairement si tu en utilises.

Côté exécution, un `update` ne peut pas tourner indéfiniment : il est coupé à
20 000 instructions (« boucle sans fin ? »). La mémoire des listes et textes est
de 5 Ko. Une liste va jusqu'à 1024 éléments. C'est large pour un jeu ou un outil,
mais ça veut dire : pas de tableau géant, et pas de `while True` sans sortie.

Pour tout le reste — la liste exhaustive des fonctions, des touches, des
opérateurs, des messages d'erreur — garde [litescript.md](litescript.md) ouvert
à côté.
