# Street Delivery (PSP / PPSSPP)

Jeu d'action open-world inspiré de GTA, jouable sur PSP et dans **PPSSPP**.

Josard, jeune livreur, récupère un sac de marchandise auprès de Paul puis doit le
livrer à Vincent, à l'autre bout de la ville. Deux options : prendre une voiture
garée, ou voler une voiture de passage en éjectant son chauffeur.

## Télécharger / jouer

- Dépôt : <https://github.com/cizungubashizivincent-source/delivery>
  (le dépôt demandé `visionxofficiel/delivery` n'existait pas et n'était pas
  accessible avec le compte GitHub connecté).
- Onglet **Actions** du dépôt → dernier workflow **Build Street Delivery (PSP)**.
- Télécharger l'artefact **Street-Delivery-PSP** (contient `EBOOT.PBP`).
- Un exemplaire est aussi livré sur le Bureau : `Street Delivery/EBOOT.PBP`.
- Dans PPSSPP : `Fichier > Charger…` puis sélectionner `EBOOT.PBP`
  (ou placer le fichier dans un dossier et l'ouvrir depuis le menu).
- Sur une vraie PSP : copier le dossier dans `PSP/GAME/Street Delivery/`.

## Commandes

| Touche | Action |
| --- | --- |
| Stick / D-pad | Se déplacer, tourner |
| Croix | Parler, entrer dans une voiture, sortir le chauffeur, descendre |
| R | Courir |
| Carré | Sauter (à pied) / frein à main (en voiture) |
| L | Frein à main |
| Select | Recommencer |
| Start | Quitter |

## Mission

1. Discussion avec Paul (plaza).
2. Trouver un véhicule : voiture garée ou voiture de circulation (Croix).
3. Conduire jusqu'au garage de Vincent, au sud-ouest (marqueur jaune).
4. Descendre et parler à Vincent.

## Personnages réels

Les trois visages proviennent des photos fournies par le joueur
(`assets/photos/josard.jpg`, `paul.jpg`, `vincent.jpg`). Ils sont découpés et
appliqués en texture sur la tête des personnages 3D, et affichés en portrait
pendant les dialogues. `tools/make_assets.py` régénère `src/assets_gen.c`
(déjà commité, donc la compilation ne nécessite ni Python ni Pillow).

## Compilation

Le build se fait automatiquement sur GitHub Actions
(`.github/workflows/build.yml`, image `pspdev/pspdev`). En local, avec PSPSDK :

```sh
make          # produit EBOOT.PBP
```

## Structure

```
src/main.c        jeu complet (ville, voitures, physique, dialogues, HUD)
src/assets_gen.c  textures générées (visages + police)
assets/photos/    photos originales
tools/            génération des textures
```

## Limites du prototype

- Ville générée procéduralement, pas une reproduction d'une ville réelle.
- Personnages low-poly avec visages photo : l'objectif est identifiable et
  jouable, pas du photoréalisme complet.
- Pas d'audio, pas de sauvegarde.
