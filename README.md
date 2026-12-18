# Compagnon

Une petite boule orange qui se balade sur ton bureau Linux ou macOS.

![Compagnon au sol, au plafond et sur les murs](docs/apercu.png)

- Elle marche en bas de l'écran, grimpe aux murs et se promène au plafond, en pivotant
  en douceur dans les coins.
- Elle s'arrête, saute, fait la sieste et te parle de temps en temps.
- **Clic gauche** : elle te dit quelque chose.
- **Glisser-déposer** : attrape-la et lance-la, elle rebondit !
- **Clic droit** : menu (animations, accessoires, couleur, taille, doubles, dodo, grimper…).

### Animations

Il danse (avec des notes de musique), fait coucou, des roulades, s'étire et bâille au
réveil, regarde autour de lui et envoie des cœurs quand tu lui fais un câlin.

![Les animations et les couleurs](docs/animations.png)

Il fait aussi des saltos, des pirouettes, rigole, éternue (« ATCHOUM ! »), médite en
lévitant, tape du pied quand il s'ennuie, et suit ta souris des yeux quand elle passe
près de lui. De temps en temps, il fait une pirouette pour changer de tenue tout seul.

Si tu laisses ta souris sur son passage, il se penche en avant et **la pousse** devant
lui (« Pousse-toi, petite souris ! »). Si le curseur ne veut pas bouger, il abandonne et
fait demi-tour.

Sous **Wayland**, les programmes n'ont pas le droit de déplacer le curseur : par défaut
il fait seulement semblant. Coche **« Pousse vraiment ma souris »** dans le clic droit :
le bureau demande ton accord une fois (portail « contrôle à distance »), puis il s'en
souvient. Sur X11, Windows ou macOS, l'option est cochée d'office et peut être décochée.

![Salto, pirouette, rire, éternuement, méditation…](docs/animations2.png)

Il jongle avec trois balles, a le hoquet (« Hic ! »), gonfle des bulles de chewing-gum
qui lui éclatent à la figure, grelotte sous les flocons, joue avec un papillon et lit
un livre en tournant les pages.

![Jonglage, hoquet, chewing-gum, froid, papillon, lecture](docs/animations3.png)

Il soulève des haltères en comptant ses répétitions, souffle des bulles de savon,
croque un cookie, joue à « coucou caché », regarde les étoiles à la lunette et
réfléchit jusqu'à ce qu'une ampoule s'allume (« Eurêka ! »).

![Haltères, bulles de savon, cookie, coucou, étoiles, réflexion](docs/animations4.png)

Il joue aussi au yo-yo (avec le « tour du monde »), saute à la corde, gratte la guitare,
peint un tableau sur son chevalet, arrose une fleur qui pousse sous tes yeux et se prend
en selfie.

![Yo-yo, corde à sauter, guitare, peinture, fleur, selfie](docs/animations5.png)

Et encore : il fait voler un cerf-volant, enchaîne les pompes, pêche un poisson dans une
flaque, sort un lapin d'un chapeau haut-de-forme, construit un château de cartes (qui
finit toujours par s'écrouler) et se retrouve parfois sous un petit nuage de pluie.

![Cerf-volant, pompes, pêche, magie, château de cartes, pluie](docs/animations6.png)

C'est aussi un petit savant : il récite des formules (« E = mc² ! Merci Albert. »,
« e^(iπ) + 1 = 0 »), des chiffres sur la nature et des citations célèbres, surtout
quand il lit. Ses doubles en discutent entre eux.

Ses pattes sont articulées (cuisse, genou, tibia, coussinet) : les pieds restent posés
au sol pendant la marche, se lèvent l'un après l'autre et se replient en vol.

![Les pattes en mouvement](docs/pattes.png)

### Couleurs

Orange, bleu, vert, violet, rose, jaune, menthe, gris… ou **arc-en-ciel**, qui change
doucement de teinte. La couleur choisie est gardée d'une session à l'autre.

### Accessoires

Clic droit → **Accessoires** :

- **Chapeau** : haut-de-forme, casquette, bonnet de Noël, couronne, chapeau de fête,
  béret, casque hi-fi, chapeau de sorcier, chapeau de cowboy, casque de chantier.
- **Lunettes** : rondes, de soleil, monocle, lunettes 3D, cœur, étoiles, aviateur,
  pixel, masque de plongée avec tuba, lunettes d'intello.
- **Autour du cou** : nœud papillon, écharpe, écharpe de foot, collier de fleurs,
  médaille d'or, cravate.
- **Dans la patte** : baguette magique, canne, tasse de café, ballon de baudruche,
  parapluie, ballon de foot.
- **Costume** : super-héros à cape, toile d'araignée, héros de la nuit, ninja,
  astronaute, vampire, pirate. Des costumes originaux, inspirés des super-héros sans
  copier ceux de personnages existants.

Il commente son nouveau look, garde ses accessoires d'une session à l'autre, et chaque
double reçoit les siens au hasard. De temps en temps, il fait une pirouette pour changer
de tenue tout seul.

![Costumes et lunettes](docs/costumes.png)

![Les accessoires](docs/accessoires.png)

- **Casque hi-fi** : des notes de musique flottent autour de lui et il danse plus souvent.
- **Baguette magique** : Animations → « Lance un sort » pour changer de couleur ; il lui
  arrive aussi de jeter un sort à un double tout proche.
- **Canne** : posée au sol, elle suit ses pas quand il marche.

![Casque, baguette et canne](docs/objets.png)

- **Ballon de foot** : il roule à ses pieds quand il marche, et il jongle quand il danse.

![Écharpe de foot, sorcier, cowboy, chantier et autres](docs/accessoires2.png)

### Taille

Clic droit → **Taille** : normal, petit (÷ 1,5, par défaut) ou tout petit (÷ 2). Le réglage
s'applique à tous les doubles et est gardé d'une session à l'autre.

### Les doubles

Menu **« Fais un double ! »** (et de temps en temps, il se dédouble tout seul) : un
nouveau compagnon d'une autre couleur est éjecté à côté de lui. Les doubles se
cherchent, discutent ensemble, puis dansent, se font un câlin ou sautent de joie. Ils
réagissent aussi quand tu en lances un. Il se dédouble tout seul jusqu'à 6 compagnons,
et tu peux en créer jusqu'à 8 avec le menu.

Ils ne se marchent pas dessus : pour discuter, ils se placent côte à côte, et s'ils se
retrouvent l'un sur l'autre, ils s'écartent à petits pas. Leurs bulles ne se recouvrent
pas non plus : la plus récente se décale à côté ou au-dessus de l'autre, et chaque bulle
reste affichée le temps de la lire. Seul le compagnon principal a une icône dans la
barre des tâches.

Elle est écrite en C++ avec Qt 6 et consomme environ 1 % d'un cœur de CPU (par compagnon) :
elle ralentit sa cadence quand elle ne fait rien. Sa fenêtre ne bloque pas les clics :
seuls le compagnon et sa bulle sont cliquables, le reste laisse passer la souris vers
les fenêtres en dessous.

## Télécharger

Des versions prêtes à l'emploi sont sur la page
[Releases](https://github.com/Steph2CX/compagnon/releases/latest) :

- **Linux** : `Compagnon-Linux-x86_64.AppImage`. Rends-la exécutable
  (`chmod +x Compagnon-Linux-x86_64.AppImage`) puis lance-la. Si elle refuse de
  démarrer, installe `libfuse2` (`sudo apt install libfuse2`).
- **macOS** (12 ou plus récent, Intel ou Apple Silicon) : `Compagnon-macOS.dmg`. Glisse
  Compagnon dans Applications. L'appli n'est pas signée par Apple : la première fois,
  macOS la bloque. Ouvre alors Réglages Système → Confidentialité et sécurité →
  « Ouvrir quand même », ou tape `xattr -dr com.apple.quarantine /Applications/Compagnon.app`.

## Compiler soi-même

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

### macOS

Dépendances : Qt 6 et CMake via [Homebrew](https://brew.sh) (`brew install qt cmake`).

```bash
cmake -B build -DCMAKE_PREFIX_PATH=$(brew --prefix qt)
cmake --build build
$(brew --prefix qt)/bin/macdeployqt build/Compagnon.app   # appli autonome
codesign --force --deep --sign - build/Compagnon.app
ditto build/Compagnon.app /Applications/Compagnon.app
```

Le compagnon apparaît sur tous les bureaux (Spaces), même au-dessus des applis en plein
écran. Pour « Pousse vraiment ma souris », autorise Compagnon dans Réglages Système →
Confidentialité et sécurité → Accessibilité.

## Wayland

Sous Wayland, une application ne peut pas choisir la position de sa fenêtre.
Le compagnon passe donc automatiquement par XWayland (`QT_QPA_PLATFORM=xcb`).
