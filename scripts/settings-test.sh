#!/usr/bin/env bash
# Paramètres et règles de l'accueil : activation de l'Horloge (désactivée par
# défaut), affichage de l'heure, date et heure, HOME bloqué en partie, tuile
# Quitter. Captures dans output/settings-test/.
set -euo pipefail
cd "$(dirname "$0")/.."
make sim -j8 >/dev/null
mkdir -p output/settings-test
cd output/settings-test
rm -f ./*.bmp storage.bin
export SDL_VIDEODRIVER=offscreen LW_THEMES=../themes.bin LW_STORAGE=storage.bin
run() { LW_SCRIPT="$1" timeout 400 ../sim/liteworks | grep -E "Capture" || true; }

# Accueil : Chronomètre, Minuteur, Compte à rebours, Maths, Python, Mini-jeux (dossier),
# Paramètres, Quitter.
# Paramètres (touche 7 deux fois) > Extensions et dossiers > Horloge activée.
S="1500:6 2500:6 3400:shot:01-parametres.bmp 3500:down 3600:ok 4300:shot:02-extensions.bmp"
S+=" 4400:ok 4520:shot:02b-interrupteur-anime.bmp 4900:shot:02c-horloge-activee.bmp 5000:back"
# Retour sur « Extensions » ; Affichage de l'heure 7 lignes plus bas, puis Date et heure.
for i in $(seq 0 6); do S+=" $((5400 + i * 100)):down"; done
S+=" 6200:ok 6800:shot:03-affichage-heure.bmp 6900:back"
S+=" 7200:down 7300:ok 7700:shot:04-date-heure.bmp"
S+=" 7800:right 7900:right 8000:right 8100:up 8200:right 8300:4 8400:5 8800:shot:05-date-heure-reglee.bmp"
S+=" 8900:ok 9400:back"
# Accueil : Horloge en 1re tuile ; HOME y revient. Horloge : OK = accueil.
S+=" 10200:home 11200:shot:06-home-accueil.bmp 11300:ok 12200:shot:07-horloge.bmp 12300:ok 13100:shot:08-retour.bmp"
# Snake (dossier Mini-jeux = 8e tuile avec l'Horloge, puis 1) : partie lancée, HOME ignoré ;
# pause puis HOME = accueil.
S+=" 13200:6 14200:6 14800:1 15300:1 16100:ok 17100:home 17600:shot:09-snake-home-bloque.bmp"
S+=" 17700:ok 18100:home 18800:shot:10-snake-pause-home.bmp"
# Tuile Quitter (8e avec l'Horloge : touche 8, OK) : confirmation ; HOME annule, puis Quitter.
S+=" 18900:8 20200:ok 20700:shot:11-quitter.bmp"
S+=" 20800:home 21100:shot:12-home-annule.bmp 21200:ok 21400:right 21500:ok 22500:shot:13-ne-doit-pas-exister.bmp 22600:quit"
run "$S"
