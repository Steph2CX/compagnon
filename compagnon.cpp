// Compagnon de bureau : une petite boule orange qui se balade sur ton bureau Linux.
//
//   - Elle marche en bas de l'écran, grimpe aux murs, marche au plafond,
//     s'arrête, saute, fait la sieste...
//   - Clic gauche : elle te parle
//   - Glisser-déposer : attrape-la et lance-la, elle rebondit !
//   - Clic droit : menu (la faire dormir, grimper, suivre la souris, quitter...)
//
// Dépendance : Qt 6 (paquet qt6-base-dev)
// Compilation : voir CMakeLists.txt, ou
//   g++ -O2 -std=c++17 -fPIC compagnon.cpp -o compagnon $(pkg-config --cflags --libs Qt6Widgets)

#include <QApplication>
#include <QCursor>
#include <QFont>
#include <QFontMetricsF>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPointer>
#include <QActionGroup>
#include <QScreen>
#include <QSettings>
#include <QTimer>
#include <QTransform>
#include <QWidget>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace {

// Taille de la fenêtre selon l'endroit où il se trouve (perso + place pour la bulle).
constexpr int W = 220, H = 200;    // au sol
constexpr int HC = 215;            // au plafond (largeur W)
constexpr int WW = 310, HW = 160;  // sur un mur
constexpr double FEET = 12;        // marge entre les pieds et le bord de l'écran
constexpr double CENTER_UP = 40;   // centre du corps, au-dessus des pieds
// Taille du perso (1 = normale). La fenêtre garde sa taille pour la bulle,
// seul le dessin du perso est réduit.
double SCALE = 1 / 1.5;  // « Petit » par défaut
struct TailleOpt { const char *name; double scale; };
const TailleOpt TAILLES[] = {{"Normal", 1.0}, {"Petit (÷ 1,5)", 1 / 1.5}, {"Tout petit (÷ 2)", 0.5}};

// Toute la logique est exprimée en « pas » de 1/40 s (FPS). Pour économiser le CPU,
// on ne se réveille vraiment à 40 Hz que quand ça bouge vite (saut, lancer, drag) ;
// sinon on tourne moins vite et on avance de plusieurs pas à la fois.
constexpr int FPS = 40;
constexpr int FPS_WALK = 25;
constexpr int FPS_IDLE = 10;
constexpr int FPS_SLEEP = 5;
constexpr double GRAVITY = 0.9;
constexpr double WALK_SPEED = 1.8;
constexpr double CLIMB_SPEED = 1.3;

struct Palette {
    const char *name;
    QColor body, dark, light;
};
const Palette PALETTES[] = {
    {"Orange", QColor("#D97757"), QColor("#A9553A"), QColor("#F2A385")},
    {"Bleu", QColor("#5B9BD5"), QColor("#3A6EA5"), QColor("#9CC5EE")},
    {"Vert", QColor("#6DBE6D"), QColor("#458A45"), QColor("#A8E0A8")},
    {"Violet", QColor("#9B7BD9"), QColor("#6E4FA9"), QColor("#C6B2F0")},
    {"Rose", QColor("#E07AA8"), QColor("#A84E78"), QColor("#F4B0CF")},
    {"Jaune", QColor("#E8C14A"), QColor("#B08E25"), QColor("#F5DD8C")},
    {"Menthe", QColor("#5CC8B4"), QColor("#36917F"), QColor("#9FE6D8")},
    {"Gris", QColor("#8A8F98"), QColor("#5C616A"), QColor("#C0C4CA")},
};
constexpr int N_PALETTES = int(sizeof(PALETTES) / sizeof(PALETTES[0]));
constexpr int RAINBOW = N_PALETTES;  // index spécial : couleur qui change en continu

// ------------------------------------------------------------- accessoires
const char *const HATS[] = {"Aucun", "Haut-de-forme", "Casquette", "Bonnet de Noël",
                            "Couronne", "Chapeau de fête", "Béret", "Casque hi-fi"};
// hauteur du haut du chapeau par rapport au haut du corps (l'antenne sort au-dessus)
const double HAT_TOP[] = {0, -23, -11, -21, -16, -37, -14, -8};
const char *const GLASSES[] = {"Aucunes", "Lunettes rondes", "Lunettes de soleil"};
const char *const NECKS[] = {"Rien", "Nœud papillon", "Écharpe"};
const char *const ITEMS[] = {"Rien", "Baguette magique", "Canne"};
constexpr int N_HATS = 8, N_GLASSES = 3, N_NECKS = 3, N_ITEMS = 3;
constexpr int HAT_CASQUE = 7, ITEM_BAGUETTE = 1, ITEM_CANNE = 2;
const QStringList PHRASES_OBJET[N_ITEMS] = {
    {},
    {"Abracadabra !", "Je suis un grand magicien !", "Par la barbe de Merlin !", "Attention, je vais te transformer en grenouille !"},
    {"Je me promène comme un gentleman.", "Avec ma canne, je suis très chic.", "Ah, la jeunesse...", "Toc, toc, toc..."},
};
const QStringList PHRASES_CHAPEAU[N_HATS] = {
    {},
    {"Je suis très distingué.", "Un peu de classe, que diable !", "Haut-de-forme et haute estime."},
    {"Yo !", "Casquette vissée, prêt à coder.", "Trop stylé, non ?"},
    {"Ho ho ho !", "Tu as été sage cette année ?", "Joyeux Noël !"},
    {"Inclinez-vous devant le roi !", "Je suis le roi du bureau.", "Ma couronne brille, hein ?"},
    {"C'est la fête !", "Youpi, des cotillons !", "On fête quoi aujourd'hui ?"},
    {"Bonjour, une baguette ?", "Très chic, ce béret.", "Oh là là, c'est artistique !"},
    {"J'écoute du bon son !", "Boum tchak, boum tchak...", "Tu veux écouter ?", "Monte le volume !"},
};

const QColor INK("#2B1D17");
const QColor HEART("#E8455F");
const QColor BLUSH(255, 140, 140, 150);

const QStringList PHRASES = {
    "Coucou !",
    "Tu codes encore ?",
    "Pense à boire de l'eau !",
    "C'est pas un bug, c'est une feature.",
    "sudo fais-moi un café",
    "Ton bureau est très spacieux !",
    "Ça compile ? Ça compile !",
    "J'ai lu tes logs. Courage.",
    "rm -rf ennui/",
    "Je surveille tes fenêtres...",
    "Une petite pause ?",
    "Tu as pensé à git commit ?",
    "Je marche, donc je suis.",
    "Linux, c'est la vie.",
    "Tu veux que je range ta corbeille ?",
    "Allez, on y croit !",
    // geek
    "Il marche sur ma machine, moi.",
    "Tu as essayé de l'éteindre et de le rallumer ?",
    "Segmentation fault (core dumped)... je rigole !",
    "Les tabulations ou les espaces ? Réfléchis bien.",
    "Je suis compilé en C++, je suis rapide !",
    "Encore un petit apt upgrade ?",
    "Qui a laissé un TODO ici ?",
    "Ton historique bash me fait peur.",
    "Un vrai dev lit la doc. Parfois.",
    "Ctrl+S ! Vite, Ctrl+S !",
    "J'ai 99 problèmes, mais pas de fuite mémoire.",
    "Je consomme à peine 1 % de CPU, moi.",
    "Vim ou Emacs ? Je ne juge pas...",
    "Il y a 10 sortes de gens : ceux qui comprennent le binaire...",
    "Ce n'est pas un bug, c'est mon cousin.",
    "Le code propre, c'est le code qu'on n'a pas encore écrit.",
    "Et si on ajoutait encore une fonctionnalité ?",
    "Compiler, c'est un peu comme méditer.",
    // bien-être
    "Redresse-toi, ton dos te dira merci !",
    "Cligne des yeux, l'écran ne va pas s'enfuir.",
    "Tu as mangé un truc aujourd'hui ?",
    "Va prendre l'air cinq minutes !",
    "Un étirement ? Allez, les bras en l'air !",
    "Tu fais du super boulot, tu sais.",
    "Respire... inspire... expire...",
    // perso
    "J'aime bien me promener sur ta barre des tâches.",
    "Tu crois que j'ai une jolie antenne ?",
    "Mon étoile capte le wifi, je crois.",
    "Je suis une boule, mais une boule heureuse.",
    "Quelqu'un a vu ma cinquième patte ?",
    "Je m'ennuie un peu... lance-moi !",
    "J'ai fait le tour de l'écran, c'est grand !",
    "Psst ! Clic droit pour mon menu secret.",
    "Je suis ton plus grand fan.",
    "On fait une partie de quelque chose ?",
    "Tu me présentes à tes autres fenêtres ?",
    "J'ai cru voir passer un curseur !",
    "La vie de boule orange, c'est pas de tout repos.",
    "Si tu t'ennuies, je peux faire des sauts !",
};
const QStringList PHRASES_LANCE = {
    "Wiiiiii !", "Aaaah !", "Encore ! Encore !", "J'ai le tournis...",
    "Je vole !", "Youhouuu !", "Attention, j'arrive !", "C'était génial !",
    "Ma tête tourne...", "Mission spatiale réussie !", "Plus haut la prochaine fois !",
};
const QStringList PHRASES_ATTRAPE = {
    "Hé ! Pose-moi !", "Ouh là, c'est haut !", "On va où ?",
    "Doucement avec mes pattes !", "J'ai le vertige !", "Ça chatouille !",
    "Tu m'emmènes en voyage ?", "Au secours, un enlèvement !", "Je pèse pas trop lourd ?",
};
const QStringList PHRASES_MUR = {
    "Je suis un gecko !", "Escalade !", "Vue imprenable d'ici !",
    "Personne ne m'attrapera ici !", "Mes pattes collent, c'est pratique.",
    "Je fais le tour du propriétaire.", "Hop, à la verticale !",
};
const QStringList PHRASES_PLAFOND = {
    "Tout est à l'envers !", "J'ai le sang qui monte à la tête...",
    "Le monde vu d'en haut, c'est joli.", "Tu me vois, là-haut ?",
    "Je fais du tourisme au plafond.", "Coucou d'en haut !",
};
const QStringList PHRASES_CALIN = {
    "Hihi, ça fait du bien !", "Moi aussi je t'aime bien !", "Encore un câlin ?",
    "Ronron... ah non, ça c'est les chats.", "Tu es mon humain préféré !", "Trop mignon !",
};
const QStringList PHRASES_DANSE = {
    "♪ La la la ♪", "C'est ma chanson préférée !", "Regarde mes pas de danse !",
    "Boum boum boum !", "On met le son plus fort ?",
};
const QStringList PHRASES_LACHE = {
    "Je lâche !", "Attention en dessous !", "Geronimooo !", "Oups, j'ai glissé !",
};

std::mt19937 &rng() {
    static std::mt19937 g{std::random_device{}()};
    return g;
}
double uniform(double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng()); }
double random01() { return uniform(0.0, 1.0); }
int randint(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng()); }
const QString &choice(const QStringList &l) { return l[randint(0, int(l.size()) - 1)]; }

double now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

enum class State { Idle, Walk, Sleep, Air, Thrown, Drag, Dance, Wave, Roll, Stretch, Look };

// ----------------------------------------------------------------- les doubles
constexpr int MAX_CLONES = 8;  // chaque double coûte ~1 % de CPU

const QStringList PHRASES_MITOSE = {
    "Mitose !", "Et hop, un deuxième moi !", "Je me dédouble !", "Copier-coller !",
    "Ctrl+C, Ctrl+V !", "fork() !",
};
const QStringList PHRASES_NE = {
    "Coucou, moi !", "Tiens, je suis nouveau ici.", "Je suis le double !",
    "Salut l'original !", "Ça fait bizarre d'exister !",
};
const QStringList PHRASES_REACTION = {
    "Ça va ? Pas trop de bobo ?", "Wouah, quel vol !", "Moi aussi je veux voler !",
    "Atterrissage parfait !", "Hé, fais attention !", "10 sur 10 !",
};

// Fin d'une conversation : ce qu'ils font ensemble après.
enum class End { None, Dance, Hug, Wave, Jump };
struct Dialogue {
    QStringList lines;  // alternées : celui qui vient parler, puis l'autre...
    End end;
};
// {moi} = la couleur de celui qui parle, {toi} = celle de l'autre.
const Dialogue DIALOGUES[] = {
    {{"Salut toi !", "Oh, salut ! On se connaît ?", "Je crois que tu es... moi ?", "Trop bizarre !"}, End::Wave},
    {{"Tu as vu ce que tape l'humain ?", "Oui... il y a encore un bug.", "On l'aide ?", "Nan, on fait la sieste."}, End::None},
    {{"Il fait beau sur le bureau aujourd'hui.", "Un peu trop de fenêtres à mon goût.", "C'est vrai, c'est encombré."}, End::None},
    {{"Tu veux danser ?", "Avec plaisir !", "Musique !"}, End::Dance},
    {{"Je suis le vrai !", "Non, c'est moi le vrai !", "On est tous les deux vrais...", "Ah oui, bien vu."}, End::Hug},
    {{"Tu as mangé quoi ?", "Des octets, comme d'hab.", "Miam, des octets !"}, End::None},
    {{"Câlin ?", "Câlin !"}, End::Hug},
    {{"J'ai grimpé jusqu'au plafond ce matin !", "Frimeur...", "Jaloux !"}, End::Jump},
    {{"Psst... tu entends le ventilateur ?", "Oui, l'humain compile encore.", "Courage, l'humain !"}, End::Wave},
    {{"J'aime bien ton {toi}.", "Merci ! Ton {toi} est pas mal non plus !", "Hihi !"}, End::Hug},
    {{"On fait la course ?", "Prêt... feu...", "Partez !"}, End::Jump},
    {{"Tu crois qu'on est combien ?", "Aucune idée, je ne sais compter qu'en binaire.", "Ça fait 10 alors !"}, End::None},
    {{"Pierre, feuille, ciseaux !", "Feuille !", "Ciseaux ! J'ai gagné !", "Revanche !"}, End::Jump},
    {{"Tu as pensé à boire de l'eau ?", "On n'a pas de bouche pour boire...", "Ah. Bon, l'humain alors !"}, End::Wave},
};

// Petit cœur dessiné en chemin (centre (x, y), taille s).
QPainterPath heartPath(double x, double y, double s) {
    QPainterPath h;
    h.moveTo(x, y + s * 0.35);
    h.cubicTo(x - s * 1.1, y - s * 0.35, x - s * 0.45, y - s * 1.05, x, y - s * 0.45);
    h.cubicTo(x + s * 0.45, y - s * 1.05, x + s * 1.1, y - s * 0.35, x, y + s * 0.35);
    return h;
}
enum class Surface { Floor, Left, Right, Ceiling };

}  // namespace

class Compagnon : public QWidget {
public:
    // from == nullptr : le compagnon principal ; sinon un double né de « from ».
    explicit Compagnon(Compagnon *from = nullptr) : isMain(from == nullptr) {
        setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        zFont.setBold(true);
        bubbleFont.setBold(true);
        all.push_back(this);

        geo = QApplication::primaryScreen()->availableGeometry();
        stateUntil = now() + 2;

        if (isMain) {
            // préférences gardées d'une session à l'autre (~/.config/compagnon/compagnon.conf)
            colorIndex = std::clamp(settings.value("couleur", 0).toInt(), 0, RAINBOW);
            climbEnabled = settings.value("contour", true).toBool();
            SCALE = std::clamp(settings.value("taille", 1 / 1.5).toDouble(), 0.3, 1.0);
            hat = std::clamp(settings.value("chapeau", 0).toInt(), 0, N_HATS - 1);
            glasses = std::clamp(settings.value("lunettes", 0).toInt(), 0, N_GLASSES - 1);
            neck = std::clamp(settings.value("cou", 0).toInt(), 0, N_NECKS - 1);
            item = std::clamp(settings.value("objet", 0).toInt(), 0, N_ITEMS - 1);
            x = geo.x() + randint(0, std::max(1, geo.width() - W));
            y = ground();
        } else {
            // un double : autre couleur, éjecté du côté où il y a de la place
            do colorIndex = randint(0, N_PALETTES - 1);
            while (colorIndex == from->colorIndex && N_PALETTES > 1);
            climbEnabled = from->climbEnabled;
            // chaque double a ses propres accessoires, au hasard
            hat = random01() < 0.6 ? randint(1, N_HATS - 1) : 0;
            glasses = random01() < 0.3 ? randint(1, N_GLASSES - 1) : 0;
            neck = random01() < 0.3 ? randint(1, N_NECKS - 1) : 0;
            item = random01() < 0.25 ? randint(1, N_ITEMS - 1) : 0;
            x = from->x;
            y = from->y - 1;
            int dir = (right() - x > x - left()) ? 1 : -1;
            facing = dir;
            vx = dir * uniform(4, 7);
            vy = -uniform(10, 13);
            state = State::Air;
            squash = 0.5;
        }
        place();

        timer = new QTimer(this);
        timer->setTimerType(Qt::CoarseTimer);  // laisse le noyau regrouper les réveils
        connect(timer, &QTimer::timeout, this, [this] { tick(); });
        timer->start(1000 / (isMain ? FPS_IDLE : FPS));
        if (isMain)
            QTimer::singleShot(800, this, [this] { say(salut()); });
        else
            QTimer::singleShot(300, this, [this] { say(choice(PHRASES_NE), 2.5); });
    }

    ~Compagnon() override {
        if (partner) {  // libère celui avec qui il discutait
            partner->inConvo = false;
            partner->partner = nullptr;
            partner->setState(State::Idle, 1);
        }
        all.erase(std::remove(all.begin(), all.end(), this), all.end());
        if (all.empty()) QTimer::singleShot(0, qApp, &QApplication::quit);
    }

protected:
    // ----------------------------------------------------------------- souris
    void mousePressEvent(QMouseEvent *e) override {
        QPoint p = e->globalPosition().toPoint();
        if (e->button() == Qt::LeftButton) {
            pressPos = p;
            dragOffset = p - pos();
            lastMouse.clear();
            lastMouse.push_back({now(), p});
        } else if (e->button() == Qt::RightButton) {
            showMenu(p);
        }
    }

    void mouseMoveEvent(QMouseEvent *e) override {
        if (!dragOffset) return;
        QPoint p = e->globalPosition().toPoint();
        if (state != State::Drag && (p - pressPos).manhattanLength() > 6) {
            turning = false;
            if (surface != Surface::Floor) {
                // décroché d'un mur : il reprend sa forme « debout », le corps sous le curseur
                setSurface(Surface::Floor);
                dragOffset = QPoint(W / 2, int(H - FEET - CENTER_UP * SCALE));
            }
            state = State::Drag;
            targetU.reset();
            say(choice(PHRASES_ATTRAPE), 2);
            applyRate();
        }
        if (state == State::Drag) {
            QPoint np = p - *dragOffset;
            x = np.x();
            y = np.y();
            place();
            lastMouse.push_back({now(), p});
            if (lastMouse.size() > 6) lastMouse.erase(lastMouse.begin(), lastMouse.end() - 6);
        }
    }

    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) return;
        if (state == State::Drag) {
            auto [t0, p0] = lastMouse.front();
            auto [t1, p1] = lastMouse.back();
            double dt = std::max(t1 - t0, 1e-3) * FPS;
            vx = std::clamp((p1.x() - p0.x()) / dt, -40.0, 40.0);
            vy = std::clamp((p1.y() - p0.y()) / dt, -40.0, 40.0);
            y = std::min(y, ground());
            if (std::abs(vx) + std::abs(vy) > 12) say(choice(PHRASES_LANCE), 2);
            setState(State::Thrown, 10);
            if (onGround() && vy >= 0) setState(State::Idle, 2);
        } else {
            if (state == State::Sleep) {
                say("Hein ?! Je dormais pas !", 2.5);
                setState(State::Idle, 2);
            } else if (random01() < 0.35) {
                hug();
            } else {
                say(choice(PHRASES));
                jump(8);
            }
        }
        dragOffset.reset();
    }

    // ------------------------------------------------------------------ dessin
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        // Le perso est toujours dessiné « debout » ; on tourne le repère selon le bord.
        p.save();
        p.translate(anchorLocal());
        p.rotate(angle());
        p.scale(SCALE, SCALE);
        p.translate(-W / 2.0, -(H - FEET));
        drawBody(p);
        p.restore();

        if (!bubblePix.isNull() && !turning) p.drawPixmap(0, 0, bubblePix);
    }

private:
    // ------------------------------------------------------------------ outils
    double ground() const { return geo.y() + geo.height() - H; }
    double left() const { return geo.x(); }
    double right() const { return geo.x() + geo.width() - W; }
    double wallTop() const { return geo.y() + HW / 2.0; }
    double wallBottom() const { return geo.y() + geo.height() - HW / 2.0; }
    bool onGround() const { return surface != Surface::Floor || y >= ground() - 0.5; }

    // Position le long du bord : x (fenêtre) au sol et au plafond, y des pieds sur un mur.
    double &u() { return (surface == Surface::Left || surface == Surface::Right) ? wy : x; }
    double uMin() const { return (surface == Surface::Left || surface == Surface::Right) ? wallTop() : left(); }
    double uMax() const { return (surface == Surface::Left || surface == Surface::Right) ? wallBottom() : right(); }
    // Sens du « regard » du perso quand il avance dans le sens des u croissants.
    int uSign() const { return (surface == Surface::Floor || surface == Surface::Left) ? 1 : -1; }

    QSize winSize() const {
        switch (surface) {
            case Surface::Floor: return {W, H};
            case Surface::Ceiling: return {W, HC};
            default: return {WW, HW};
        }
    }
    QPointF anchorLocal() const {  // où sont les pieds dans la fenêtre
        if (turning) return turnPoint() - QPointF(turnRect.topLeft());
        switch (surface) {
            case Surface::Floor: return {W / 2.0, H - FEET};
            case Surface::Ceiling: return {W / 2.0, FEET};
            case Surface::Left: return {FEET, HW / 2.0};
            case Surface::Right: return {WW - FEET, HW / 2.0};
        }
        return {};
    }
    double angle() const {
        if (turning) return turnA0 + turnDelta * turnEase();
        switch (surface) {
            case Surface::Floor: return 0;
            case Surface::Left: return 90;
            case Surface::Right: return -90;
            case Surface::Ceiling: return 180;
        }
        return 0;
    }
    QPoint winPos() const {
        switch (surface) {
            case Surface::Floor: return {int(x), int(y)};
            case Surface::Ceiling: return {int(x), geo.y()};
            case Surface::Left: return {geo.x(), int(wy - HW / 2.0)};
            case Surface::Right: return {geo.x() + geo.width() - WW, int(wy - HW / 2.0)};
        }
        return {};
    }
    QPointF bodyCenterScreen() const {
        return QPointF(winPos()) + anchorLocal() + QTransform().rotate(angle()).map(QPointF(0, -CENTER_UP * SCALE));
    }

    void place() {
        QRect r = turning ? turnRect : QRect(winPos(), winSize());
        if (r != geometry()) setGeometry(r);  // un déplacement de fenêtre coûte cher au compositeur
    }

    // ----- virage dans un coin : les pieds suivent une courbe qui passe par le coin,
    // et le corps pivote progressivement de 90°.
    double turnProgress() const { return std::clamp((t - turnStart) / turnDur, 0.0, 1.0); }
    double turnEase() const {
        double q = turnProgress();
        return q * q * (3 - 2 * q);  // démarrage et arrivée en douceur
    }
    QPointF turnPoint() const {
        double q = turnEase();
        return (1 - q) * (1 - q) * turnA + 2 * (1 - q) * q * turnK + q * q * turnB;
    }
    QPointF anchorScreen() const { return QPointF(winPos()) + anchorLocal(); }

    void setSurface(Surface s) {
        surface = s;
        if (!bubble.isEmpty()) layoutBubble();
        place();
        update();
    }

    static QString salut() {
        std::time_t tt = std::time(nullptr);
        int h = std::localtime(&tt)->tm_hour;
        if (h >= 23 || h < 5) return "Il est tard... tu devrais dormir !";
        if (h < 11) return "Bonjour ! Bien dormi ?";
        if (h < 14) return "C'est bientôt l'heure de manger ?";
        if (h < 18) return "Coucou ! Je viens me promener.";
        return "Bonsoir ! On bosse encore ?";
    }

    void say(const QString &text, double duration = 3.5) {
        bubble = text;
        bubbleUntil = now() + duration;
        layoutBubble();  // dessinée une seule fois, puis simplement recopiée
        update();
    }

    void setState(State s, double duration) {
        state = s;
        stateUntil = now() + duration;
        animStart = t;
        applyRate();
    }

    // ------------------------------------------------------------- animations
    void hug() {
        heartsStart = t;
        heartsUntil = t + 60;  // 1,5 s
        say(choice(PHRASES_CALIN), 2.5);
        applyRate();
    }

    // Coup de baguette : étincelles, et la couleur change.
    // target == nullptr : il se change lui-même ; sinon il transforme un double.
    void castSpell(Compagnon *target = nullptr) {
        if (item != ITEM_BAGUETTE) return;
        setState(State::Wave, 2.5);
        spellStart = t;
        say(random01() < 0.5 ? "Abracadabra !" : "Bibbidi... euh, Abracadabra !", 2);
        QPointer<Compagnon> tp = target ? target : this;
        QTimer::singleShot(1000, this, [tp] {
            if (!tp) return;
            int c;
            do c = randint(0, N_PALETTES - 1);
            while (c == tp->colorIndex);
            tp->spellStart = tp->t;
            tp->setColor(c);
        });
    }

    void dance() {
        if (surface != Surface::Floor || !onGround()) return;
        setState(State::Dance, uniform(3.5, 5.5));
        if (random01() < 0.6) say(choice(PHRASES_DANSE), 2.5);
    }

    void wave() {
        setState(State::Wave, 2.5);
        say(random01() < 0.5 ? "Coucou !" : "Youhou, je suis là !", 2);
    }

    void roll() {
        if (surface != Surface::Floor || !onGround()) return;
        // part du côté où il y a de la place
        facing = (right() - x > x - left()) ? 1 : -1;
        rollStartX = x;
        setState(State::Roll, 3);
        if (random01() < 0.5) say("Roulaaade !", 1.5);
    }

    void stretch(bool talk = true) {
        setState(State::Stretch, 2.5);
        if (talk) say("Aaaaah... (bâillement)", 2);
    }

    void lookAround() {
        setState(State::Look, 3);
        if (random01() < 0.4) say(random01() < 0.5 ? "Hmm ? C'était quoi ce bruit ?" : "Il y a quelqu'un ?", 2);
    }

    // Couleurs actuelles (la palette « arc-en-ciel » tourne doucement).
    void colors(QColor &body, QColor &dark, QColor &light) const {
        if (colorIndex == RAINBOW) {
            double h = std::fmod(t / 800.0, 1.0);
            body = QColor::fromHsvF(h, 0.60, 0.85);
            dark = QColor::fromHsvF(h, 0.65, 0.66);
            light = QColor::fromHsvF(h, 0.45, 0.95);
        } else {
            body = PALETTES[colorIndex].body;
            dark = PALETTES[colorIndex].dark;
            light = PALETTES[colorIndex].light;
        }
    }

    // slot 0 = chapeau, 1 = lunettes, 2 = cou, 3 = dans la patte
    void setAccessory(int slot, int value, bool talk = true) {
        static const char *const keys[] = {"chapeau", "lunettes", "cou", "objet"};
        int &v = slot == 0 ? hat : slot == 1 ? glasses : slot == 2 ? neck : item;
        v = value;
        if (isMain) settings.setValue(keys[slot], value);
        squash = 0.35;
        if (!bubble.isEmpty()) layoutBubble();
        if (talk) {
            if (value == 0)
                say("Je l'enlève, ça grattait un peu.", 2);
            else if (slot == 0 && !PHRASES_CHAPEAU[value].isEmpty())
                say(choice(PHRASES_CHAPEAU[value]), 2.5);
            else if (slot == 3)
                say(choice(PHRASES_OBJET[value]), 2.5);
            else
                say(slot == 1 ? (value == 2 ? "Trop cool avec mes lunettes de soleil." : "Je vois tout, maintenant !")
                              : "Tu aimes mon nouveau look ?", 2.5);
        }
        update();
    }

    // Change la taille de tous les compagnons (réglage commun).
    void setScale(double s) {
        SCALE = s;
        settings.setValue("taille", s);
        for (Compagnon *c : all) {
            if (!c->bubble.isEmpty()) c->layoutBubble();
            c->squash = 0.4;
            c->update();
        }
        say(s < 0.99 ? "Je me fais tout petit !" : "Me revoilà en grand !", 2);
    }

    void setColor(int idx) {
        colorIndex = idx;
        if (isMain) settings.setValue("couleur", idx);
        squash = 0.4;
        heartsStart = t;
        heartsUntil = t + 40;
        if (idx == RAINBOW)
            say("Je suis tout en couleurs !", 2.5);
        else
            say(QString("Me voilà en %1 !").arg(QString(PALETTES[idx].name).toLower()), 2.5);
        update();
    }

    // Choisit la cadence du timer selon ce qu'il fait : inutile de redessiner
    // 40 fois par seconde un perso qui dort.
    void applyRate() {
        if (!timer) return;
        int fps = FPS_IDLE;
        if (turning || state == State::Drag || state == State::Air || state == State::Thrown || state == State::Roll ||
            !onGround() || vy < 0)
            fps = FPS;
        else if (state == State::Walk || state == State::Dance || state == State::Wave ||
                 state == State::Stretch || state == State::Look || t < heartsUntil)
            fps = FPS_WALK;
        else if (state == State::Sleep)
            fps = FPS_SLEEP;
        int iv = 1000 / fps;
        if (timer->interval() != iv) timer->setInterval(iv);
    }

    // ------------------------------------------------------------ comportement
    void walkTo(double target, bool corner) {
        targetU = std::clamp(target, uMin(), uMax());
        cornerOnArrive = corner;
        setState(State::Walk, 30);
    }

    // Va jusqu'à un bout du bord actuel pour passer sur le bord suivant.
    void walkToCorner(int dir = 0) {
        if (dir == 0) dir = random01() < 0.5 ? -1 : 1;
        walkTo(dir < 0 ? uMin() : uMax(), true);
    }

    void chooseNext() {
        double r = random01();
        if (surface == Surface::Floor) {
            // rencontre avec un double, ou (rarement) il se dédouble tout seul
            if (all.size() > 1 && random01() < 0.25 && seekFriend()) return;
            if (all.size() < 4 && random01() < 0.012) {
                duplicate();
                setState(State::Idle, 2);
                return;
            }
            if (hat == HAT_CASQUE && random01() < 0.15) {
                dance();
                return;
            }
            if (item == ITEM_BAGUETTE && random01() < 0.06) {
                // transforme un double tout proche, s'il y en a un
                Compagnon *cible = nullptr;
                for (Compagnon *c : all)
                    if (c != this && !c->isMain && c->available() && std::abs(c->x - x) < 300) cible = c;
                if (cible) {
                    facing = cible->x > x ? 1 : -1;
                    castSpell(cible);
                    return;
                }
            }
            if (r < 0.28) {
                walkTo(uniform(left(), right()), false);
            } else if (r < 0.38) {
                if (climbEnabled)
                    walkToCorner();
                else
                    walkTo(uniform(left(), right()), false);
            } else if (r < 0.50) {
                setState(State::Idle, uniform(2, 5));
            } else if (r < 0.58) {
                setState(State::Sleep, uniform(6, 14));
                say("Petite sieste...", 2);
            } else if (r < 0.68) {
                jump();
            } else if (r < 0.75) {
                dance();
            } else if (r < 0.80) {
                wave();
            } else if (r < 0.85) {
                roll();
            } else if (r < 0.89) {
                stretch();
            } else if (r < 0.93) {
                lookAround();
            } else {
                setState(State::Idle, 3);
                if (item && random01() < 0.25)
                    say(choice(PHRASES_OBJET[item]));
                else
                    say(hat && random01() < 0.25 ? choice(PHRASES_CHAPEAU[hat]) : choice(PHRASES));
            }
        } else {
            const QStringList &ici = surface == Surface::Ceiling ? PHRASES_PLAFOND : PHRASES_MUR;
            if (r < 0.28) {
                walkTo(uniform(uMin(), uMax()), false);
            } else if (r < 0.55) {
                walkToCorner();
            } else if (r < 0.65) {
                letGo();
            } else if (r < 0.72) {
                setState(State::Idle, uniform(2, 4));
            } else if (r < 0.79) {
                setState(State::Sleep, uniform(5, 10));
                say(surface == Surface::Ceiling ? "Je dors comme une chauve-souris..." : "Petite sieste verticale...", 2);
            } else if (r < 0.85) {
                wave();
            } else if (r < 0.91) {
                lookAround();
            } else {
                setState(State::Idle, 3);
                say(random01() < 0.6 ? choice(ici) : choice(PHRASES));
            }
        }
    }

    // Arrivé au bout d'un bord : il tourne le coin et continue sur le suivant.
    void turnCorner() {
        const QPointF fromA = anchorScreen();
        const QRect fromR(winPos(), winSize());
        const double fromAngle = angle();
        const bool atMin = u() <= uMin() + 0.5;
        Surface next = surface;
        double nu = 0;
        int dir = 1;  // sens de marche sur le nouveau bord (en u)
        switch (surface) {
            case Surface::Floor:
                next = atMin ? Surface::Left : Surface::Right;
                nu = wallBottom();
                dir = -1;  // il monte
                break;
            case Surface::Left:
                if (atMin) { next = Surface::Ceiling; nu = left(); dir = 1; }
                else { next = Surface::Floor; nu = left(); dir = 1; }
                break;
            case Surface::Right:
                if (atMin) { next = Surface::Ceiling; nu = right(); dir = -1; }
                else { next = Surface::Floor; nu = right(); dir = -1; }
                break;
            case Surface::Ceiling:
                next = atMin ? Surface::Left : Surface::Right;
                nu = wallTop();
                dir = 1;  // il descend
                break;
        }
        surface = next;
        u() = nu;
        if (next == Surface::Floor) {
            y = ground();
            vx = vy = 0;
        }
        facing = dir * uSign();

        // animation du virage, dans une fenêtre qui couvre les deux bords
        const QPointF toA = anchorScreen();
        const bool fromWall = fromAngle == 90 || fromAngle == -90;
        turnA = fromA;
        turnB = toA;
        turnK = fromWall ? QPointF(fromA.x(), toA.y()) : QPointF(toA.x(), fromA.y());
        turnA0 = fromAngle;
        turnDelta = std::remainder(angle() - fromAngle, 360.0);
        turnRect = fromR.united(QRect(winPos(), winSize()));
        turnStart = t;
        turnDur = 34;  // ~0,85 s
        turning = true;
        setSurface(next);

        if (next != Surface::Floor && random01() < 0.35)
            say(choice(next == Surface::Ceiling ? PHRASES_PLAFOND : PHRASES_MUR), 2.5);

        // Il continue un bout de chemin, et parfois fait carrément le tour de l'écran.
        if (random01() < 0.4)
            walkToCorner(dir);
        else
            walkTo(dir < 0 ? uniform(uMin(), u()) : uniform(u(), uMax()), false);
    }

    // Il se décroche d'un mur ou du plafond et tombe.
    void letGo(bool talk = true) {
        if (surface == Surface::Floor) return;
        QPointF c = bodyCenterScreen();
        turning = false;
        surface = Surface::Floor;
        x = std::clamp(c.x() - W / 2.0, left(), right());
        y = std::min(c.y() - (H - FEET - CENTER_UP * SCALE), ground() - 1);
        vx = vy = 0;
        targetU.reset();
        squash = 0.3;
        setSurface(Surface::Floor);
        setState(State::Air, 5);
        if (talk) say(choice(PHRASES_LACHE), 2);
    }

    void jump(double power = 0) {
        if (surface != Surface::Floor || !onGround()) return;
        vy = -(power > 0 ? power : uniform(11, 16));
        vx = facing * uniform(0, 3);
        squash = 0.3;
        setState(State::Air, 5);
    }

    // Un pas de physique (1/40 s).
    void physicsStep() {
        vy += GRAVITY;
        x += vx;
        y += vy;
        vx *= 0.995;
        if (x < left()) {
            x = left();
            vx = std::abs(vx) * 0.7;
        } else if (x > right()) {
            x = right();
            vx = -std::abs(vx) * 0.7;
        }
        if (y < geo.y()) {
            y = geo.y();
            vy = std::abs(vy) * 0.5;
        }
        if (y >= ground()) {
            y = ground();
            if (vy > 6) {  // rebond
                vy = -vy * 0.45;
                vx *= 0.6;
                squash = 0.5;
            } else {
                vy = 0;
                vx = 0;
                if (state == State::Thrown) reactToLanding();
                if (state == State::Air || state == State::Thrown) setState(State::Idle, uniform(1, 3));
            }
        }
        if (std::abs(vx) > 0.5) facing = vx > 0 ? 1 : -1;
    }

    void tick() {
        double n = now();
        // nombre de pas de 1/40 s écoulés depuis le dernier réveil (borné après une mise en veille)
        double k = std::clamp((n - lastTick) * FPS, 0.25, 8.0);
        lastTick = n;
        t += k;

        if (!bubble.isEmpty() && n > bubbleUntil) {
            bubble.clear();
            bubblePix = QPixmap();
        }

        // clignement des yeux
        if (blink > 0)
            blink -= k;
        else if (random01() < 1 - std::pow(1 - 0.012, k))
            blink = 5;

        squash *= std::pow(0.85, k);

        if (state == State::Drag) {
            update();
            return;
        }

        if (turning) {
            phase += 0.35 * k;
            if (turnProgress() >= 1) {
                turning = false;
                squash = 0.25;
                place();
            }
            update();
            applyRate();
            return;
        }

        // physique (en l'air) : pas fixes pour rester stable quelle que soit la cadence
        if (surface == Surface::Floor && (!onGround() || vy < 0)) {
            for (long s = std::max(1L, std::lround(k)); s > 0; --s) {
                physicsStep();
                if (onGround() && vy == 0) break;
            }
            place();
            update();
            applyRate();
            return;
        }

        // suivre la souris (seulement au sol)
        if (follow && state != State::Sleep) {
            if (surface != Surface::Floor) {
                letGo(false);
                say("J'arrive !", 2);
                return;
            }
            double mx = QCursor::pos().x() - W / 2.0;
            if (std::abs(mx - x) > 30) {
                targetU = std::clamp(mx, left(), right());
                cornerOnArrive = false;
                state = State::Walk;
                stateUntil = n + 1;
            } else if (state == State::Walk) {
                setState(State::Idle, 1);
            }
        }

        if (state == State::Walk) {
            if (!targetU) {
                setState(State::Idle, 2);
            } else {
                const double speed = (surface == Surface::Floor ? WALK_SPEED : CLIMB_SPEED) * k;
                double &pos = u();
                double d = *targetU - pos;
                if (std::abs(d) < speed * 1.5) {
                    pos = *targetU;
                    targetU.reset();
                    if (cornerOnArrive && climbEnabled && !follow) {
                        cornerOnArrive = false;
                        turnCorner();
                    } else if (meetTarget) {
                        tryMeet();
                    } else {
                        setState(State::Idle, uniform(1.5, 4));
                    }
                } else {
                    int dir = d > 0 ? 1 : -1;
                    facing = dir * uSign();
                    pos = std::clamp(pos + dir * speed, uMin(), uMax());
                    phase += 0.35 * k;
                }
            }
        } else if (state == State::Roll) {
            // roulade : il avance d'un tour de corps (rayon ~30 px)
            double nx = std::clamp(x + facing * 3.2 * SCALE * k, left(), right());
            bool done = nx == x || std::abs(nx - rollStartX) >= 2 * M_PI * 30 * SCALE;
            x = nx;
            if (done) {
                setState(State::Idle, uniform(1, 2.5));
                if (random01() < 0.4) say("Ouh, la tête qui tourne !", 2);
            }
        } else {
            phase *= std::pow(0.9, k);
        }

        if (n > stateUntil && !follow) {
            if (state == State::Sleep) {
                say("Mmh... j'ai bien dormi !", 2.5);
                stretch(false);  // petit étirement au réveil
            } else {
                chooseNext();
            }
        }

        place();
        update();
        applyRate();
    }

    void showMenu(const QPoint &p) {
        const bool floor = surface == Surface::Floor;
        QMenu m;
        QAction *aTalk = m.addAction("Dis quelque chose");
        QAction *aHug = m.addAction("Fais un câlin");

        QMenu *anim = m.addMenu("Animations");
        QAction *aJump = anim->addAction("Saute !");
        QAction *aDance = anim->addAction("Danse !");
        QAction *aWave = anim->addAction("Fais coucou");
        QAction *aRoll = anim->addAction("Fais une roulade");
        QAction *aStretch = anim->addAction("Étire-toi");
        QAction *aLook = anim->addAction("Regarde autour de toi");
        QAction *aSpell = anim->addAction("Lance un sort (baguette)");
        aSpell->setEnabled(item == ITEM_BAGUETTE);
        aJump->setEnabled(floor);
        aDance->setEnabled(floor);
        aRoll->setEnabled(floor);

        QAction *aClimb = m.addAction(floor ? "Grimpe au mur !" : "Redescends !");
        QAction *aSleep = m.addAction("Fais dodo");
        m.addSeparator();

        QAction *aClone = m.addAction("Fais un double !");
        aClone->setEnabled(floor && onGround() && int(all.size()) < MAX_CLONES);
        QAction *aChat = m.addAction("Va discuter avec un double");
        aChat->setEnabled(floor && all.size() > 1);
        m.addSeparator();

        QMenu *col = m.addMenu("Couleur");
        auto *group = new QActionGroup(col);
        std::vector<QAction *> colActions;
        for (int i = 0; i <= RAINBOW; ++i) {
            QAction *ca = col->addAction(i == RAINBOW ? QString("Arc-en-ciel") : QString(PALETTES[i].name));
            if (i < RAINBOW) {
                QPixmap sw(14, 14);
                sw.fill(PALETTES[i].body);
                ca->setIcon(QIcon(sw));
            } else {
                col->insertSeparator(ca);
            }
            ca->setCheckable(true);
            ca->setChecked(i == colorIndex);
            group->addAction(ca);
            colActions.push_back(ca);
        }

        QMenu *acc = m.addMenu("Accessoires");
        std::vector<std::pair<QAction *, std::pair<int, int>>> accActions;  // action -> (emplacement, choix)
        auto addSlot = [&](const char *title, const char *const *names, int n, int current, int slot) {
            QMenu *sm = acc->addMenu(title);
            auto *g = new QActionGroup(sm);
            for (int i = 0; i < n; ++i) {
                QAction *aa = sm->addAction(names[i]);
                aa->setCheckable(true);
                aa->setChecked(i == current);
                g->addAction(aa);
                accActions.push_back({aa, {slot, i}});
            }
        };
        addSlot("Chapeau", HATS, N_HATS, hat, 0);
        addSlot("Lunettes", GLASSES, N_GLASSES, glasses, 1);
        addSlot("Autour du cou", NECKS, N_NECKS, neck, 2);
        addSlot("Dans la patte", ITEMS, N_ITEMS, item, 3);
        acc->addSeparator();
        QAction *aRandAcc = acc->addAction("Au hasard !");
        QAction *aNoAcc = acc->addAction("Tout enlever");

        QMenu *sizeMenu = m.addMenu("Taille");
        auto *sizeGroup = new QActionGroup(sizeMenu);
        std::vector<QAction *> sizeActions;
        for (const TailleOpt &o : TAILLES) {
            QAction *sa = sizeMenu->addAction(o.name);
            sa->setCheckable(true);
            sa->setChecked(std::abs(o.scale - SCALE) < 0.01);
            sizeGroup->addAction(sa);
            sizeActions.push_back(sa);
        }

        QAction *aFollow = m.addAction("Suis ma souris");
        aFollow->setCheckable(true);
        aFollow->setChecked(follow);
        QAction *aWalls = m.addAction("Se balade sur le contour de l'écran");
        aWalls->setCheckable(true);
        aWalls->setChecked(climbEnabled);
        m.addSeparator();
        QAction *aQuit = m.addAction(all.size() > 1 ? "Au revoir (celui-ci)" : "Au revoir");
        QAction *aQuitAll = nullptr;
        if (all.size() > 1) aQuitAll = m.addAction("Au revoir tout le monde");

        QAction *a = m.exec(p);
        if (!a) return;
        for (int i = 0; i <= RAINBOW; ++i)
            if (a == colActions[i]) return setColor(i);
        for (size_t i = 0; i < sizeActions.size(); ++i)
            if (a == sizeActions[i]) return setScale(TAILLES[i].scale);
        for (auto &[act, v] : accActions)
            if (a == act) return setAccessory(v.first, v.second);
        if (a == aRandAcc) {
            setAccessory(0, randint(1, N_HATS - 1), false);
            setAccessory(1, random01() < 0.5 ? randint(1, N_GLASSES - 1) : 0, false);
            setAccessory(2, random01() < 0.5 ? randint(1, N_NECKS - 1) : 0, false);
            setAccessory(3, random01() < 0.4 ? randint(1, N_ITEMS - 1) : 0, false);
            say("Alors, j'ai du style ?", 2.5);
            return;
        }
        if (a == aNoAcc) {
            for (int sl = 0; sl < 4; ++sl) setAccessory(sl, 0, false);
            say("Tout nu, comme au premier jour !", 2.5);
            return;
        }
        if (a == aTalk) {
            say(choice(PHRASES));
        } else if (a == aHug) {
            hug();
        } else if (a == aJump) {
            jump(17);
        } else if (a == aDance) {
            follow = false;
            dance();
        } else if (a == aWave) {
            wave();
        } else if (a == aRoll) {
            follow = false;
            roll();
        } else if (a == aStretch) {
            stretch();
        } else if (a == aLook) {
            lookAround();
        } else if (a == aSpell) {
            castSpell();
        } else if (a == aClimb) {
            if (surface == Surface::Floor) {
                follow = false;
                climbEnabled = true;
                // vers le mur le plus proche
                walkToCorner(x - left() < right() - x ? -1 : 1);
                say("C'est parti pour l'escalade !", 2);
            } else {
                letGo();
            }
        } else if (a == aSleep) {
            follow = false;
            setState(State::Sleep, 20);
        } else if (a == aFollow) {
            follow = !follow;
            say(follow ? "Je te suis !" : "OK, je me balade.", 2);
        } else if (a == aWalls) {
            climbEnabled = !climbEnabled;
            if (isMain) settings.setValue("contour", climbEnabled);
            if (climbEnabled) {
                say("Je vais explorer les bords !", 2);
            } else {
                cornerOnArrive = false;
                if (surface != Surface::Floor) letGo(false);
                say("D'accord, je reste par terre.", 2);
            }
        } else if (a == aClone) {
            duplicate();
        } else if (a == aChat) {
            follow = false;
            if (!seekFriend()) say("Ils sont tous occupés...", 2);
        } else if (a == aQuit) {
            if (all.size() > 1) {
                say("Salut les copains !", 2);
                QTimer::singleShot(1200, this, [this] { hide(); deleteLater(); });
            } else {
                say("À plus tard !", 5);
                QTimer::singleShot(1200, qApp, &QApplication::quit);
            }
        } else if (a == aQuitAll) {
            for (Compagnon *c : all) c->say(c == this ? "À plus tard !" : "Au revoir !", 5);
            QTimer::singleShot(1500, qApp, &QApplication::quit);
        }
    }

    // --------------------------------------------------- doubles et discussions
    void duplicate() {
        if (surface != Surface::Floor || !onGround() || int(all.size()) >= MAX_CLONES) return;
        squash = 0.6;
        say(choice(PHRASES_MITOSE), 2);
        auto *c = new Compagnon(this);
        c->show();
    }

    // Un double libre pour discuter (au sol, pas occupé).
    bool available() const {
        return surface == Surface::Floor && onGround() && !inConvo && !follow &&
               (state == State::Idle || state == State::Walk);
    }

    // Choisit un double libre et marche jusqu'à lui.
    bool seekFriend() {
        if (surface != Surface::Floor || !onGround()) return false;
        std::vector<Compagnon *> libres;
        for (Compagnon *c : all)
            if (c != this && c->available()) libres.push_back(c);
        if (libres.empty()) return false;
        Compagnon *f = libres[randint(0, int(libres.size()) - 1)];
        meetTarget = f;
        // l'autre l'attend sur place en le regardant
        f->targetU.reset();
        f->cornerOnArrive = false;
        f->setState(State::Idle, 12);
        f->facing = x > f->x ? 1 : -1;
        walkTo(f->x + (f->x > x ? -95 : 95), false);
        if (std::abs(f->x - x) < 120) tryMeet();
        return true;
    }

    void tryMeet() {
        Compagnon *f = meetTarget;
        meetTarget = nullptr;
        if (f && f->available() && available() && std::abs(f->x - x) < 220)
            startConversation(f);
        else
            setState(State::Idle, uniform(1.5, 3));
    }

    void startConversation(Compagnon *o) {
        const int di = randint(0, int(std::size(DIALOGUES)) - 1);
        inConvo = o->inConvo = true;
        partner = o;
        o->partner = this;
        facing = o->x > x ? 1 : -1;
        o->facing = -facing;
        const double len = DIALOGUES[di].lines.size() * 2.4 + 5;
        for (Compagnon *c : {this, o}) {
            c->targetU.reset();
            c->cornerOnArrive = false;
            c->setState(State::Idle, len);
        }
        convoStep(di, 0);
    }

    void convoStep(int di, int i) {
        Compagnon *o = partner;
        const bool ok = inConvo && o && o->inConvo && state == State::Idle && o->state == State::Idle;
        const Dialogue &d = DIALOGUES[di];
        if (!ok || i >= int(d.lines.size())) {
            endConversation(ok ? d.end : End::None);
            return;
        }
        Compagnon *sp = (i % 2 == 0) ? this : o;
        Compagnon *other = (i % 2 == 0) ? o : this;
        QString line = d.lines[i];
        line.replace("{moi}", sp->colorName()).replace("{toi}", other->colorName());
        sp->say(line, 2.3);
        sp->squash = 0.15;
        QTimer::singleShot(2400, this, [this, di, i] { convoStep(di, i + 1); });
    }

    void endConversation(End end) {
        Compagnon *o = partner;
        inConvo = false;
        partner = nullptr;
        if (o) {
            o->inConvo = false;
            o->partner = nullptr;
        }
        for (Compagnon *c : {this, o}) {
            if (!c || c->state != State::Idle) continue;
            switch (end) {
                case End::Dance: c->dance(); break;
                case End::Hug: c->hug(); c->setState(State::Idle, 2); break;
                case End::Wave: c->setState(State::Wave, 2.5); break;
                case End::Jump: c->jump(); break;
                case End::None: c->setState(State::Idle, uniform(1, 3)); break;
            }
        }
    }

    // Les doubles proches réagissent quand l'un d'eux atterrit après un lancer.
    void reactToLanding() {
        for (Compagnon *c : all) {
            if (c == this || !c->available() || c->state == State::Sleep) continue;
            if (std::abs(c->x - x) > 400 || random01() < 0.4) continue;
            double lx = x;
            QPointer<Compagnon> cp = c;
            QTimer::singleShot(randint(400, 1200), c, [cp, lx] {
                if (!cp || !cp->available()) return;
                cp->facing = lx > cp->x ? 1 : -1;
                cp->say(choice(PHRASES_REACTION), 2.5);
            });
        }
    }

    QString colorName() const {
        return colorIndex == RAINBOW ? QString("arc-en-ciel") : QString(PALETTES[colorIndex].name).toLower();
    }

    // Le perso, dans son repère « debout » (pieds en (W/2, H - FEET)).
    void drawBody(QPainter &p) {
        const double cx = W / 2.0;
        const double base = H - FEET;  // niveau des pieds
        const bool walking = state == State::Walk;
        const bool dragged = state == State::Drag;
        const bool sleeping = state == State::Sleep;
        const bool dancing = state == State::Dance;
        const bool waving = state == State::Wave;
        const bool rolling = state == State::Roll;
        const bool stretching = state == State::Stretch;
        const bool looking = state == State::Look;
        const bool airborne = !onGround() && !dragged;
        const bool loved = t < heartsUntil;
        const double at = t - animStart;  // temps écoulé dans l'animation (pas de 1/40 s)

        QColor cBody, cDark, cLight;
        colors(cBody, cDark, cLight);

        // déformation (rebond / respiration)
        double breath = std::sin(t * 0.08) * (sleeping ? 1.5 : 0.8);
        double sq = squash;
        double bw = 66 * (1 + sq * 0.5);
        double bh = 52 * (1 - sq * 0.4) + breath;
        double bob = walking ? std::abs(std::sin(phase)) * 3 : 0;
        if (dragged) {
            bh += 6;
            bw -= 4;
        }
        double stretchK = 0;
        if (stretching) {  // il s'étire vers le haut puis se tasse
            stretchK = std::sin(std::min(1.0, at / 100.0) * M_PI);
            bh += 14 * stretchK;
            bw -= 8 * stretchK;
        }
        if (dancing) {
            double beat = std::abs(std::sin(at * 0.2));
            bob = beat * 6;
            bh -= (1 - beat) * 4;
            bw += (1 - beat) * 4;
        }

        const double legsH = 14;
        double bodyBottom = base - legsH - bob;
        QRectF body(cx - bw / 2, bodyBottom - bh, bw, bh);

        // ombre (ne tourne pas avec le corps)
        if (!dragged && !airborne) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 50));
            p.drawEllipse(QRectF(cx - 34, base - 4, 68, 9));
        }

        p.save();
        if (dancing) {  // se dandine autour des pieds
            p.translate(cx, base);
            p.rotate(std::sin(at * 0.1) * 12);
            p.translate(-cx, -base);
        } else if (rolling) {  // tourne sur lui-même autour du centre du corps
            double c = base - legsH - 26;
            p.translate(cx, c);
            p.rotate((x - rollStartX) / (30.0 * SCALE) * 180 / M_PI);
            p.translate(-cx, -c);
        }

        // pattes articulées : hanche cachée sous le corps, genou, pied posé au sol
        const double legX[4] = {-21, -8, 8, 21};
        const double seg = (legsH + 4) / 2.0 * 1.13;  // longueur cuisse = tibia (genoux un peu pliés)
        const int order[4] = {1, 2, 0, 3};             // pattes du fond d'abord, devant ensuite
        for (int i : order) {
            const bool inner = i == 1 || i == 2;
            QPointF hip(cx + legX[i] * 0.92, bodyBottom - 4);
            QPointF foot(cx + legX[i], base);
            const double ph = phase + (i % 2) * M_PI;
            if (walking) {
                // appui : le pied reste au sol et recule ; envol : il se lève et revient devant
                foot.rx() += -facing * std::cos(ph) * 5;
                foot.ry() -= std::max(0.0, std::sin(ph)) * 4;
            } else if (dancing) {
                double sd = std::sin(at * 0.2 + (i % 2) * M_PI);
                foot.rx() += sd * 2;
                foot.ry() -= std::max(0.0, sd) * 5;
            }
            if (dragged) {  // pattes qui pendouillent
                foot = hip + QPointF(std::sin(t * 0.3 + i) * 3, seg * 1.95);
            } else if (rolling) {  // pattes rentrées
                foot = hip + QPointF(0, seg * 0.9);
            } else if (airborne) {  // repliées en vol
                foot = hip + QPointF(-facing * 2, seg * 1.35);
            }
            QColor legCol = inner ? cBody.darker(125) : cBody.darker(106);
            QColor pawCol = inner ? cDark.darker(115) : cDark;
            drawLeg(p, hip, foot, seg, facing, legCol, cDark, pawCol, cLight);
        }

        // antenne en étoile
        double top = body.top();
        double wig = std::sin(t * (dancing ? 0.4 : 0.15)) * (sleeping ? 1 : dancing ? 10 : 6);
        double sx = cx + wig * 0.5 + facing * 4, sy = top - 14;
        const double starSpin = t * (dancing || loved ? 0.15 : 0.04);
        if (hat == 0) {
            p.setPen(QPen(cDark, 3, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(cx + facing * 4, top + 4), QPointF(sx, sy));
            drawStar(p, sx, sy - 2, 7 + std::sin(t * 0.2) * 1.2, starSpin, cDark, cLight);
        }

        // corps
        QPainterPath path;
        path.addRoundedRect(body, 24, 24);
        p.setPen(QPen(cDark, 2.5));
        p.setBrush(cBody);
        p.drawPath(path);
        // reflet
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 60));
        p.drawEllipse(QRectF(body.left() + 10, body.top() + 6, 18, 10));

        // bras : il fait coucou, ou tient un objet
        if (waving || item) {
            const double side = facing;
            QPointF pivot(cx + side * (bw / 2 - 5), body.center().y());
            double ang;  // 0 = bras levé, 180 = bras baissé
            if (waving)
                ang = 35 + std::sin(at * 0.45) * 28;
            else if (item == ITEM_BAGUETTE)
                ang = 75 + std::sin(t * 0.05) * 6;
            else
                ang = 150 + (walking ? std::sin(phase) * 6 : 0);
            ang *= side;
            QPointF hand = pivot + QTransform().rotate(ang).map(QPointF(0, -19));

            if (item == ITEM_CANNE) {
                // canne posée au sol, ou levée avec le bras
                const bool onFloor = !waving && !dragged && !rolling && !airborne;
                drawCane(p, hand, onFloor ? 0 : ang + 180, onFloor ? base - hand.y() : 30,
                         walking ? -facing * std::cos(phase) * 3 : 0);
            }
            p.save();
            p.translate(pivot);
            p.rotate(ang);
            p.setPen(QPen(cDark, 2));
            p.setBrush(cBody);
            p.drawRoundedRect(QRectF(-5, -22, 10, 24), 5, 5);
            p.restore();
            if (item == ITEM_BAGUETTE) drawWand(p, hand, waving ? ang + side * 20 : ang - side * 55, t - spellStart < 60 || waving);
        }

        // visage
        double fx = cx + facing * 5;
        double ey = body.top() + bh * 0.45;
        QColor blush = BLUSH;
        if (loved) blush.setAlpha(230);
        p.setPen(Qt::NoPen);
        p.setBrush(blush);
        p.drawEllipse(QRectF(fx - 25, ey + 6, 10, 6));
        p.drawEllipse(QRectF(fx + 15, ey + 6, 10, 6));

        const double eyes[2] = {-11, 11};
        const bool happy = dancing || waving || loved;
        p.setBrush(INK);
        if (sleeping || stretching || (blink > 0 && !dragged && !happy)) {
            p.setPen(QPen(INK, 2.5, Qt::SolidLine, Qt::RoundCap));
            for (double ex : eyes) p.drawLine(QPointF(fx + ex - 4, ey), QPointF(fx + ex + 4, ey));
        } else if (dragged || rolling) {
            p.setPen(QPen(INK, 2));
            p.setBrush(Qt::white);
            for (double ex : eyes) p.drawEllipse(QPointF(fx + ex, ey), 6, 6);
            p.setBrush(INK);
            for (double ex : eyes) p.drawEllipse(QPointF(fx + ex, ey + 1), 2.5, 2.5);
        } else if (happy) {  // yeux rieurs ^ ^
            p.setPen(QPen(INK, 2.5, Qt::SolidLine, Qt::RoundCap));
            p.setBrush(Qt::NoBrush);
            for (double ex : eyes) {
                QPainterPath e;
                e.moveTo(fx + ex - 4.5, ey + 2);
                e.quadTo(fx + ex, ey - 6, fx + ex + 4.5, ey + 2);
                p.drawPath(e);
            }
        } else {
            double look = looking ? std::sin(at * 0.12) * 3.5 : 0;
            p.setPen(Qt::NoPen);
            for (double ex : eyes) p.drawEllipse(QRectF(fx + ex - 3.5 + look * 0.6, ey - 5, 7, 10));
            p.setBrush(Qt::white);
            for (double ex : eyes) p.drawEllipse(QRectF(fx + ex - 1 + facing + look, ey - 3.5, 3, 3));
        }

        // bouche
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(INK, 2, Qt::SolidLine, Qt::RoundCap));
        double my = ey + 10;
        if (dragged || airborne || rolling) {
            p.setBrush(INK);
            p.drawEllipse(QRectF(fx - 4, my - 2, 8, 8));
        } else if (stretching) {  // bâillement
            p.setBrush(INK);
            double mh = 3 + 7 * stretchK;
            p.drawEllipse(QRectF(fx - 4, my - 2, 8, mh));
        } else if (sleeping) {
            p.drawLine(QPointF(fx - 3, my + 1), QPointF(fx + 3, my + 1));
        } else if (happy) {  // grand sourire
            QPainterPath mouth;
            mouth.moveTo(fx - 7, my - 1);
            mouth.quadTo(fx, my + 9, fx + 7, my - 1);
            mouth.closeSubpath();
            p.setBrush(INK);
            p.drawPath(mouth);
        } else {
            QPainterPath mouth;
            mouth.moveTo(fx - 5, my);
            mouth.quadTo(fx, my + 5, fx + 5, my);
            p.drawPath(mouth);
        }

        // accessoires
        if (neck) drawNeck(p, body, cx);
        if (glasses) drawGlasses(p, fx, ey, (dragged || rolling) ? 8.5 : 7.5);
        if (hat) {
            drawHat(p, top, cx, bw);
            double ht = top + HAT_TOP[hat];
            double hx = cx + wig * 0.35;
            p.setPen(QPen(cDark, 2.5, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(cx, ht + 2), QPointF(hx, ht - 9));
            drawStar(p, hx, ht - 11, 6 + std::sin(t * 0.2) * 1.0, starSpin, cDark, cLight);
        }
        p.restore();

        // Zzz
        if (sleeping) {
            for (int i = 0; i < 3; ++i) {
                double kk = std::fmod(t * 0.02 + i / 3.0, 1.0);
                zFont.setPointSizeF(8 + kk * 8);
                p.setFont(zFont);
                QColor c = INK;
                c.setAlpha(int(255 * (1 - kk)));
                p.setPen(c);
                p.drawText(QPointF(cx + 30 + kk * 20, body.top() - kk * 40), "z");
            }
        }

        // notes de musique (en dansant, ou doucement avec le casque)
        if (dancing || (hat == HAT_CASQUE && !sleeping && !dragged)) {
            const char *notes[3] = {"♪", "♫", "♪"};
            for (int i = 0; i < 3; ++i) {
                double kk = std::fmod(at * 0.015 + i / 3.0, 1.0);
                zFont.setPointSizeF(11 + kk * 4);
                p.setFont(zFont);
                QColor c = cDark;
                c.setAlpha(int(255 * (1 - kk)));
                p.setPen(c);
                double side = (i % 2) ? 1 : -1;
                p.drawText(QPointF(cx + side * (38 + kk * 12) - 6, body.top() + 10 - kk * 45), notes[i]);
            }
        }

        // cœurs qui s'envolent
        if (loved) {
            double prog = (t - heartsStart) / std::max(1.0, heartsUntil - heartsStart);
            p.setPen(Qt::NoPen);
            for (int i = 0; i < 3; ++i) {
                double kk = std::clamp(prog * 1.3 - i * 0.15, 0.0, 1.0);
                if (kk <= 0) continue;
                QColor c = HEART;
                c.setAlpha(int(255 * (1 - kk)));
                p.setBrush(c);
                double hx = cx + (i - 1) * 22 + std::sin(kk * 6 + i) * 4;
                p.drawPath(heartPath(hx, body.top() - 6 - kk * 40, 6 + kk * 3));
            }
        }
    }

    // Une patte en deux segments (cuisse + tibia) avec un genou calculé par
    // cinématique inverse, puis un petit coussinet au bout.
    void drawLeg(QPainter &p, QPointF hip, QPointF foot, double seg, int kneeDir, const QColor &fill,
                 const QColor &outline, const QColor &paw, const QColor &light) {
        QPointF d = foot - hip;
        double len = std::hypot(d.x(), d.y());
        const double maxLen = 2 * seg * 0.999;
        if (len > maxLen) {  // trop loin : la patte est tendue
            foot = hip + d * (maxLen / len);
            d = foot - hip;
            len = maxLen;
        }
        if (len < 1e-3) return;
        QPointF n(-d.y() / len, d.x() / len);
        if (n.x() * kneeDir < 0) n = -n;  // le genou pointe vers l'avant
        QPointF knee = (hip + foot) / 2 + n * std::sqrt(std::max(0.0, seg * seg - len * len / 4));

        QPainterPath leg;
        leg.moveTo(hip);
        leg.lineTo(knee);
        leg.lineTo(foot);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(outline, 8.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(leg);
        p.setPen(QPen(fill, 5.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(leg);

        // coussinet légèrement tourné vers l'avant
        QRectF pawRect(foot.x() - 5.5 + kneeDir * 1.5, foot.y() - 3.5, 11, 6);
        p.setPen(QPen(outline, 1.2));
        p.setBrush(paw);
        p.drawEllipse(pawRect);
        QColor hl = light;
        hl.setAlpha(110);
        p.setPen(Qt::NoPen);
        p.setBrush(hl);
        p.drawEllipse(QRectF(pawRect.left() + 2.5, pawRect.top() + 1, 4.5, 2));
    }

    // Retourne le dessin horizontalement autour de cx s'il regarde à gauche
    // (les accessoires sont dessinés pour un perso qui regarde à droite).
    void mirrorIfLeft(QPainter &p, double cx) const {
        if (facing < 0) {
            p.translate(cx, 0);
            p.scale(-1, 1);
            p.translate(-cx, 0);
        }
    }

    void drawHat(QPainter &p, double top, double cx, double bw) {
        p.save();
        mirrorIfLeft(p, cx);
        const QPen line(INK, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        switch (hat) {
            case 1: {  // haut-de-forme
                const QColor felt("#2B2B30");
                double b = top + 3;
                p.setPen(line);
                p.setBrush(felt);
                p.drawRoundedRect(QRectF(cx - 16, b - 26, 32, 27), 3, 3);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor("#C0392B"));
                p.drawRect(QRectF(cx - 15, b - 9, 30, 5));
                p.setBrush(QColor(255, 255, 255, 40));
                p.drawRect(QRectF(cx - 12, b - 24, 4, 14));
                p.setPen(line);
                p.setBrush(felt);
                p.drawEllipse(QRectF(cx - 27, b - 4, 54, 8));
                break;
            }
            case 2: {  // casquette
                const QColor red("#D64541");
                p.setPen(line);
                p.setBrush(red.darker(115));
                p.drawEllipse(QRectF(cx + 8, top + 2, 34, 9));  // visière, vers l'avant
                QPainterPath dome;
                dome.moveTo(cx - 26, top + 8);
                dome.cubicTo(cx - 26, top - 15, cx + 26, top - 15, cx + 26, top + 8);
                dome.closeSubpath();
                p.setBrush(red);
                p.drawPath(dome);
                p.setPen(QPen(red.darker(140), 1.5));
                p.drawLine(QPointF(cx, top - 9), QPointF(cx + 3, top + 7));
                p.setPen(line);
                p.setBrush(red.darker(115));
                p.drawEllipse(QPointF(cx, top - 9), 3, 2.5);
                break;
            }
            case 3: {  // bonnet de Noël, la pointe retombe derrière
                QPointF tip(cx - 26, top - 12);
                QPainterPath cone;
                cone.moveTo(cx - 25, top + 4);
                cone.quadTo(cx - 8, top - 34, tip.x(), tip.y());
                cone.quadTo(cx + 6, top - 30, cx + 25, top + 4);
                cone.closeSubpath();
                p.setPen(line);
                p.setBrush(QColor("#D93636"));
                p.drawPath(cone);
                p.setBrush(QColor("#FAFAFA"));
                p.drawRoundedRect(QRectF(cx - 28, top - 3, 56, 11), 5.5, 5.5);
                p.drawEllipse(tip, 6, 6);
                break;
            }
            case 4: {  // couronne
                QPolygonF c;
                c << QPointF(cx - 20, top + 6) << QPointF(cx - 21, top - 12) << QPointF(cx - 10, top - 2)
                  << QPointF(cx, top - 16) << QPointF(cx + 10, top - 2) << QPointF(cx + 21, top - 12)
                  << QPointF(cx + 20, top + 6);
                p.setPen(QPen(QColor("#9A6F0B"), 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.setBrush(QColor("#F2C14E"));
                p.drawPolygon(c);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(255, 255, 255, 90));
                p.drawRect(QRectF(cx - 17, top - 1, 34, 2));
                p.setBrush(QColor("#E0344B"));
                p.drawEllipse(QPointF(cx, top + 2), 3, 3);
                p.setBrush(QColor("#3A7BD5"));
                p.drawEllipse(QPointF(cx - 21, top - 12), 2.5, 2.5);
                p.drawEllipse(QPointF(cx + 21, top - 12), 2.5, 2.5);
                p.setBrush(QColor("#E0344B"));
                p.drawEllipse(QPointF(cx, top - 16), 2.5, 2.5);
                break;
            }
            case 5: {  // chapeau de fête rayé
                QPainterPath cone;
                cone.moveTo(cx - 15, top + 4);
                cone.lineTo(cx, top - 32);
                cone.lineTo(cx + 15, top + 4);
                cone.closeSubpath();
                p.setPen(Qt::NoPen);
                p.setBrush(QColor("#F7D046"));
                p.drawPath(cone);
                p.save();
                p.setClipPath(cone);
                p.setPen(QPen(QColor("#E8559A"), 4));
                for (int i = -3; i < 6; ++i)
                    p.drawLine(QPointF(cx - 20, top + 4 - i * 9), QPointF(cx + 20, top - 10 - i * 9));
                p.restore();
                p.setPen(line);
                p.setBrush(Qt::NoBrush);
                p.drawPath(cone);
                p.setBrush(QColor("#4FC3F7"));
                p.drawEllipse(QPointF(cx, top - 33), 5, 5);
                break;
            }
            case 7: {  // casque hi-fi
                const double ex = bw / 2 + 1;
                QPainterPath band;
                band.moveTo(cx - ex + 3, top + 16);
                band.cubicTo(cx - ex + 1, top - 12, cx + ex - 1, top - 12, cx + ex - 3, top + 16);
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(INK, 7, Qt::SolidLine, Qt::RoundCap));
                p.drawPath(band);
                p.setPen(QPen(QColor("#4A4A55"), 4, Qt::SolidLine, Qt::RoundCap));
                p.drawPath(band);
                for (int sd : {-1, 1}) {
                    QRectF cup(cx + sd * ex - 6, top + 10, 12, 20);
                    p.setPen(line);
                    p.setBrush(QColor("#2E2E36"));
                    p.drawRoundedRect(cup, 5, 5);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor("#27C2D6"));
                    p.drawRoundedRect(cup.adjusted(sd > 0 ? 6 : 2, 4, sd > 0 ? -2 : -6, -4), 2, 2);
                }
                break;
            }
            case 6: {  // béret, posé un peu en arrière
                const QColor navy("#2C3E70");
                p.setPen(line);
                p.setBrush(navy);
                p.drawRoundedRect(QRectF(cx - 2, top - 15, 4, 7), 2, 2);
                p.drawEllipse(QRectF(cx - 32, top - 10, 56, 17));
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(255, 255, 255, 45));
                p.drawEllipse(QRectF(cx - 22, top - 7, 18, 5));
                break;
            }
        }
        p.restore();
    }

    // Canne : crosse dans la main, tige de longueur len. angle 0 = verticale vers le bas.
    void drawCane(QPainter &p, QPointF hand, double angle, double len, double tipOff) {
        p.save();
        p.translate(hand);
        p.rotate(angle);
        const double f = facing;
        QPainterPath cane;
        cane.moveTo(tipOff, len);
        cane.lineTo(0, -2);
        cane.cubicTo(0, -9, f * 9, -9, f * 9, -2);  // la crosse
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(INK, 5.5, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(cane);
        p.setPen(QPen(QColor("#8B5A2B"), 3, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(cane);
        p.setPen(QPen(QColor("#D9B26F"), 3, Qt::SolidLine, Qt::RoundCap));
        p.drawPoint(QPointF(tipOff, len));  // embout doré
        p.restore();
    }

    // Baguette magique tenue par la main, orientée selon angle (0 = vers le haut).
    void drawWand(QPainter &p, QPointF hand, double angle, bool sparkling) {
        QPointF dir = QTransform().rotate(angle).map(QPointF(0, -1));
        QPointF tip = hand + dir * 20;
        p.setPen(QPen(INK, 4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(hand - dir * 3, tip);
        p.setPen(QPen(QColor("#3B2A4A"), 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(hand - dir * 3, tip);
        p.setPen(QPen(Qt::white, 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(tip - dir * 4, tip);
        drawStar(p, tip.x() + dir.x() * 4, tip.y() + dir.y() * 4, 6, t * 0.08, QColor("#B8860B"), QColor("#FFE066"));

        // étincelles : discrètes au repos, nombreuses pendant un sort
        const int n = sparkling ? 6 : 2;
        for (int i = 0; i < n; ++i) {
            double ph = t * 0.06 + i * 2.1;
            double k = std::fmod(ph, 1.0);
            double a = i * 2.4 + std::floor(ph) * 1.7;
            double rr = (sparkling ? 8 + k * 16 : 6 + k * 6);
            QPointF c = tip + dir * 4 + QPointF(std::cos(a), std::sin(a)) * rr;
            QColor col = (i % 2) ? QColor("#FFE066") : QColor("#9FE6FF");
            col.setAlpha(int(230 * (1 - k)));
            double sz = (sparkling ? 3.5 : 2.5) * (1 - k * 0.5);
            QPainterPath sp;
            sp.moveTo(c.x(), c.y() - sz);
            sp.lineTo(c.x() + sz * 0.3, c.y() - sz * 0.3);
            sp.lineTo(c.x() + sz, c.y());
            sp.lineTo(c.x() + sz * 0.3, c.y() + sz * 0.3);
            sp.lineTo(c.x(), c.y() + sz);
            sp.lineTo(c.x() - sz * 0.3, c.y() + sz * 0.3);
            sp.lineTo(c.x() - sz, c.y());
            sp.lineTo(c.x() - sz * 0.3, c.y() - sz * 0.3);
            sp.closeSubpath();
            p.setPen(Qt::NoPen);
            p.setBrush(col);
            p.drawPath(sp);
        }
    }

    void drawGlasses(QPainter &p, double fx, double ey, double r) {
        const double eyes[2] = {-11, 11};
        if (glasses == 1) {  // rondes
            p.setPen(QPen(INK, 2));
            p.setBrush(QColor(255, 255, 255, 55));
            for (double ex : eyes) p.drawEllipse(QPointF(fx + ex, ey), r, r);
            p.setBrush(Qt::NoBrush);
            QPainterPath bridge;
            bridge.moveTo(fx - 11 + r, ey - 1);
            bridge.quadTo(fx, ey - 5, fx + 11 - r, ey - 1);
            p.drawPath(bridge);
        } else {  // de soleil
            p.setPen(QPen(INK, 2));
            p.setBrush(QColor("#1E1E24"));
            for (double ex : eyes) p.drawRoundedRect(QRectF(fx + ex - 8.5, ey - 6, 17, 11.5), 5, 5);
            p.drawLine(QPointF(fx - 3, ey - 3), QPointF(fx + 3, ey - 3));
            p.setPen(QPen(QColor(255, 255, 255, 140), 1.6, Qt::SolidLine, Qt::RoundCap));
            for (double ex : eyes) p.drawLine(QPointF(fx + ex - 5, ey - 3), QPointF(fx + ex - 2, ey - 3));
        }
    }

    void drawNeck(QPainter &p, const QRectF &body, double cx) {
        p.save();
        mirrorIfLeft(p, cx);
        const QPen line(INK, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        if (neck == 1) {  // nœud papillon
            QPointF c(cx + 2, body.bottom() - 6);
            QPolygonF l, r;
            l << c << QPointF(c.x() - 10, c.y() - 6) << QPointF(c.x() - 10, c.y() + 6);
            r << c << QPointF(c.x() + 10, c.y() - 6) << QPointF(c.x() + 10, c.y() + 6);
            p.setPen(line);
            p.setBrush(QColor("#C0392B"));
            p.drawPolygon(l);
            p.drawPolygon(r);
            p.drawEllipse(c, 3, 3);
        } else {  // écharpe rayée, un pan qui pend derrière
            const QColor wool("#3FA34D");
            QRectF band(body.left() + 4, body.bottom() - 10, body.width() - 8, 9);
            QRectF tail(cx - 18, body.bottom() - 6, 9, 18);
            p.setPen(line);
            p.setBrush(wool);
            p.drawRoundedRect(tail, 3, 3);
            p.drawRoundedRect(band, 4.5, 4.5);
            p.setPen(QPen(QColor(255, 255, 255, 170), 2));
            for (double yy : {tail.top() + 9, tail.top() + 14}) p.drawLine(QPointF(tail.left() + 1.5, yy), QPointF(tail.right() - 1.5, yy));
            for (double xx = band.left() + 12; xx < band.right() - 6; xx += 12)
                p.drawLine(QPointF(xx, band.top() + 2), QPointF(xx, band.bottom() - 2));
        }
        p.restore();
    }

    void drawStar(QPainter &p, double sx, double sy, double r, double rot, const QColor &dark, const QColor &light) {
        QPainterPath path;
        for (int i = 0; i < 8; ++i) {
            double rr = (i % 2 == 0) ? r : r * 0.4;
            double a = rot + i * M_PI / 4;
            QPointF pt(sx + std::cos(a) * rr, sy + std::sin(a) * rr);
            if (i == 0)
                path.moveTo(pt);
            else
                path.lineTo(pt);
        }
        path.closeSubpath();
        p.setPen(QPen(dark, 1.5));
        p.setBrush(light);
        p.drawPath(path);
    }

    // Dessine la bulle (toujours à l'endroit) dans une image de la taille de la fenêtre,
    // une seule fois par phrase ou par changement de bord.
    void layoutBubble() {
        const QSize ws = winSize();
        const bool wall = surface == Surface::Left || surface == Surface::Right;
        const double bodyDepth = 12 + (100 - HAT_TOP[hat]) * SCALE;  // distance pieds -> bout de l'antenne + marge
        const double maxText = wall ? ws.width() - bodyDepth - 12 - 20 : W - 30;

        const int flags = Qt::AlignCenter | Qt::TextWordWrap;
        QRectF br = QFontMetricsF(bubbleFont).boundingRect(QRectF(0, 0, maxText, 300), flags, bubble);
        const double bw = br.width() + 20, bh = br.height() + 12;
        const double cx = ws.width() / 2.0, cy = ws.height() / 2.0;

        QRectF rect;
        QPolygonF tail;
        switch (surface) {
            case Surface::Floor: {
                double bx = std::clamp(cx - bw / 2, 2.0, ws.width() - bw - 2);
                double by = std::max(2.0, (H - FEET - (14 + 52 + 30 - HAT_TOP[hat]) * SCALE) - bh);
                rect = QRectF(bx, by, bw, bh);
                tail << QPointF(cx - 7, rect.bottom() - 1) << QPointF(cx + 2, rect.bottom() + 9)
                     << QPointF(cx + 7, rect.bottom() - 1);
                break;
            }
            case Surface::Ceiling: {
                double bx = std::clamp(cx - bw / 2, 2.0, ws.width() - bw - 2);
                double by = std::min(FEET + bodyDepth, ws.height() - bh - 2);
                rect = QRectF(bx, by, bw, bh);
                tail << QPointF(cx - 7, rect.top() + 1) << QPointF(cx + 2, rect.top() - 9)
                     << QPointF(cx + 7, rect.top() + 1);
                break;
            }
            case Surface::Left:
            case Surface::Right: {
                double by = std::clamp(cy - bh / 2, 2.0, ws.height() - bh - 2);
                double bx = surface == Surface::Left ? FEET + bodyDepth : ws.width() - FEET - bodyDepth - bw;
                rect = QRectF(bx, by, bw, bh);
                double ex = surface == Surface::Left ? rect.left() : rect.right();
                double s = surface == Surface::Left ? -1 : 1;
                tail << QPointF(ex - s, cy - 7) << QPointF(ex + s * 9, cy + 2) << QPointF(ex - s, cy + 7);
                break;
            }
        }

        const qreal dpr = devicePixelRatioF();
        bubblePix = QPixmap(ws * dpr);
        bubblePix.setDevicePixelRatio(dpr);
        bubblePix.fill(Qt::transparent);
        QPainter p(&bubblePix);
        p.setRenderHint(QPainter::Antialiasing);
        p.setFont(bubbleFont);

        QPainterPath path;
        path.addRoundedRect(rect, 10, 10);
        QPainterPath tailPath;
        tailPath.addPolygon(tail);
        tailPath.closeSubpath();
        path = path.united(tailPath);
        p.setPen(QPen(INK, 2));
        p.setBrush(QColor(255, 253, 248));
        p.drawPath(path);
        p.setPen(INK);
        p.drawText(rect, flags, bubble);
    }

    // ------------------------------------------------------------------- état
    QRect geo;
    Surface surface = Surface::Floor;
    double x = 0, y = 0, vx = 0, vy = 0;  // fenêtre au sol / en l'air
    double wy = 0;                         // hauteur des pieds sur un mur
    int facing = 1;
    State state = State::Idle;
    double stateUntil = 0;
    std::optional<double> targetU;
    bool cornerOnArrive = false;
    bool climbEnabled = true;
    bool follow = false;
    double phase = 0;
    double t = 0;
    double blink = 0;
    double squash = 0;
    QString bubble;
    double bubbleUntil = 0;
    QPixmap bubblePix;
    QFont bubbleFont{"Sans", 9};
    QFont zFont{"Sans", 11};
    QTimer *timer = nullptr;
    double lastTick = now();
    QSettings settings{"compagnon", "compagnon"};
    int colorIndex = 0;
    int hat = 0, glasses = 0, neck = 0, item = 0;  // accessoires (0 = aucun)
    double spellStart = -1000;
    // virage en cours
    bool turning = false;
    QPointF turnA, turnB, turnK;
    double turnA0 = 0, turnDelta = 0, turnStart = 0, turnDur = 1;
    QRect turnRect;  // début du dernier sort (étincelles)
    double animStart = 0;   // valeur de t au début de l'animation en cours
    double rollStartX = 0;
    double heartsStart = -1000, heartsUntil = -1000;

    // doubles
    static inline std::vector<Compagnon *> all;  // tous les compagnons à l'écran
    const bool isMain;
    bool inConvo = false;
    QPointer<Compagnon> partner;     // avec qui il discute
    QPointer<Compagnon> meetTarget;  // vers qui il marche pour discuter

    std::optional<QPoint> dragOffset;
    QPoint pressPos;
    std::vector<std::pair<double, QPoint>> lastMouse;
};

int main(int argc, char *argv[]) {
    // Sous Wayland, une fenêtre ne peut pas choisir sa position : on passe par XWayland.
    if (std::getenv("WAYLAND_DISPLAY") && !std::getenv("QT_QPA_PLATFORM")) setenv("QT_QPA_PLATFORM", "xcb", 1);

    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    auto *c = new Compagnon;  // détruit avec deleteLater() ; l'appli s'arrête avec le dernier
    c->show();
    return app.exec();
}
