# Compagnon

Une petite boule orange qui se balade sur ton bureau Linux.

![Compagnon au sol, au plafond et sur les murs](docs/apercu.png)

- Elle marche en bas de l'écran, grimpe aux murs et se promène au plafond.
- Elle s'arrête, saute, fait la sieste et te parle de temps en temps.
- **Clic gauche** : elle te dit quelque chose.
- **Glisser-déposer** : attrape-la et lance-la, elle rebondit !
- **Clic droit** : menu (dodo, grimper, suivre la souris, rester par terre, quitter…).

Elle est écrite en C++ avec Qt 6 et consomme environ 1 % d'un cœur de CPU : elle
ralentit sa cadence quand elle ne fait rien.

## Installation

Dépendances (Debian, Ubuntu, Kubuntu…) :

```bash
sudo apt install qt6-base-dev build-essential cmake
```

Compilation et installation dans ton dossier personnel (`~/.local`) :

```bash
cmake -B build -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build
cmake --install build
```

Elle apparaît ensuite dans la catégorie **Jeux** du menu des applications.

### Lancement au démarrage

```bash
mkdir -p ~/.config/autostart
cp ~/.local/share/applications/compagnon.desktop ~/.config/autostart/
```

## Wayland

Sous Wayland, une application ne peut pas choisir la position de sa fenêtre.
Le compagnon passe donc automatiquement par XWayland (`QT_QPA_PLATFORM=xcb`).
