# Installer LiteWorks

LiteWorks est une application externe pour les calculatrices NumWorks. Elle ne
touche pas à l'OS : elle s'installe à côté et se lance depuis le menu des
applications. Ça marche aussi sur les modèles récents (N0115, N0120) sans avoir
à les déverrouiller.

## Ce qu'il faut

- Node.js (j'utilise la version 22)
- un câble USB
- les deux fichiers du dossier `output/` :
  - `output/device/liteworks.nwa` — l'application
  - `output/themes.bin` — les thèmes et fonds d'écran

Il faut bien les deux. Le fichier `themes.bin` n'est pas optionnel : c'est là que
l'app va chercher ses thèmes. Si tu l'oublies, LiteWorks se lance mais tu n'as
aucun thème.

## Installer

Branche la calculatrice, puis, depuis le dossier du projet :

```bash
npx --yes -- nwlink@1.0.0 install-nwa --external-data output\themes.bin output\device\liteworks.nwa
```

Sur macOS ou Linux, mets des `/` à la place des `\` :

```bash
npx --yes -- nwlink@1.0.0 install-nwa --external-data output/themes.bin output/device/liteworks.nwa
```

Garde bien `nwlink@1.0.0` : les versions 0.0.x plantent sous Node 22.

Une fois que c'est fini, LiteWorks est dans le menu des applications de la calto.

## À savoir

L'installation écrase les autres applications externes déjà présentes sur la
calculatrice. Si tu en avais d'autres, elles sautent.

On ne peut pas déposer le `.nwa` directement sur le site de NumWorks. Le fichier
n'est pas une app finie : c'est `nwlink` qui termine le travail (l'édition de
liens contre le firmware) au moment de l'installation. Donc la personne qui
installe a besoin de Node et de la commande ci-dessus, pas seulement du fichier.

Bon côté des choses : si jamais quelque chose cloche à ce moment-là, l'install
s'arrête avant d'écrire quoi que ce soit sur la calculatrice. Rien n'est cassé.

## Tester sans installer

Pour juste vérifier que le fichier est bon, sans rien installer :

```bash
npx --yes -- nwlink@1.0.0 nwa-elf --external-data output\themes.bin output\device\liteworks.nwa test.elf
```
