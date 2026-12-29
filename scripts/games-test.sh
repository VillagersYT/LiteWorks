#!/usr/bin/env bash
# Jeux v0.9 : Échecs (contre l'ordi, pause, menu, deux joueurs, promotion),
# Puissance 4, 2048, Démineur. Captures dans output/games-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/games-test
cd output/games-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin LW_FLAT_HOME=1
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Accueil à plat (LW_FLAT_HOME=1, les dossiers par défaut changent) : Maths 1,
# Temps 2, Snake 3, Échecs 4, Puissance 4 5, 2048 6, Démineur 7. open K : touche K puis OK (menu prêt ~3300 ms).
open() { echo "1200:$1 2000:ok"; }
# later D "t:action ..." : décale les temps de D ms (scénarios d'origine).
later() { echo "$2" | awk -v d="$1" '{for(i=1;i<=NF;i++){split($i,a,":"); sub(/^[0-9]+/, a[1]+d, $i)} print}'; }

S="1100:shot:01-accueil.bmp 1200:4 1600:shot:02-echecs-choisi.bmp 2000:ok"
S+=" $(later 900 "3400:shot:03-echecs-menu.bmp")"
# Nouvelle partie contre l'ordi (Blancs) : e2 sélectionné, e4, réponse de l'ordi.
S+=" $(later 900 "3500:ok 4200:shot:04-plateau.bmp 4300:ok 4700:shot:05-e2-choisi.bmp 4800:up 4900:up 5300:ok")"
S+=" $(later 900 "5500:shot:06-e4-anime.bmp 8000:shot:07-reponse-ordi.bmp")"
# Cavalier g1-f3 puis Fc4.
S+=" $(later 900 "8100:right 8200:right 8300:down 8400:down 8500:ok 8600:up 8700:left 8800:up 8900:ok 11500:shot:08-cf3.bmp")"
# Pause, indice, annulation.
S+=" $(later 900 "11600:back 12100:shot:09-pause.bmp 12200:ok 12500:toolbox 15500:shot:10-indice.bmp")"
S+=" $(later 900 "15600:suppr 16200:shot:11-annule.bmp")"
# Menu des échecs : « Continuer » présent, passage en deux joueurs.
S+=" $(later 900 "16300:back 16700:down 16800:down 16900:down 17000:down 17100:down 17200:down 17300:down 17400:ok 17800:shot:12-pause-menu.bmp")"
S+=" $(later 900 "18400:shot:13-menu-continuer.bmp 18500:quit")"
run "$S"

# Relance : la partie se reprend.
S="$(open 4) $(later 1200 "3000:shot:14-relance-menu.bmp 3100:ok 3700:shot:15-reprise.bmp 3800:quit")"
run "$S"

# Deux joueurs, plateau qui se retourne : mat du lion (f3 e5 g4 Dh4#).
S="$(open 4)"
S+=" $(later 1100 "3400:down 3500:down 3600:right 3700:up 3800:ok 4400:shot:16-deux-joueurs.bmp")"
S+=" $(later 1100 "4500:right 4600:ok 4700:up 4800:ok 5600:shot:17-retourne.bmp")"
S+=" $(later 1100 "5700:right 5800:down 5900:down 6000:down 6100:down 6200:ok 6300:up 6400:up 6500:ok")"
S+=" $(later 1100 "7300:right 7400:right 7500:down 7600:down 7700:down 7800:ok 7900:up 8000:up 8100:ok")"
S+=" $(later 1100 "8900:right 9000:right 9100:right 9200:down 9300:down 9400:down 9500:down 9600:ok 9700:shot:18-dame-choisie.bmp")"
S+=" $(later 1100 "9800:left 9900:left 10000:left 10100:left 10200:up 10300:up 10400:up 10500:up 10600:ok 11600:shot:19-mat.bmp 11700:quit")"
run "$S"

# Puissance 4 contre l'ordi.
S="$(open 5)"
S+=" $(later 1000 "3500:shot:20-p4-menu.bmp 3600:ok 4400:ok 4700:shot:21-p4-chute.bmp 6500:ok 8500:ok 10500:ok")"
S+=" $(later 1000 "12500:shot:22-p4-partie.bmp 12600:quit")"
run "$S"

# 2048.
S="$(open 6)"
S+=" $(later 1000 "3500:shot:30-2048-menu.bmp 3600:ok 4300:shot:31-2048.bmp 4400:left 4440:shot:32-2048-glisse.bmp")"
S+=" $(later 1000 "4700:up 5000:right 5300:down 5600:left 5900:up 6200:right 6500:down 6800:left 7400:shot:33-2048-coups.bmp 7500:quit")"
run "$S"

# Démineur : ouverture au centre (vague), drapeau.
S="$(open 7)"
S+=" $(later 1000 "3500:shot:40-mines-menu.bmp 3600:ok 4300:ok 4400:shot:41-mines-vague.bmp 5500:shot:42-mines-ouvert.bmp")"
S+=" $(later 1000 "5600:left 5700:exe 6000:shot:43-drapeau.bmp 6100:quit")"
run "$S"
