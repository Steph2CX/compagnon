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
#include <QScreen>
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
constexpr int W = 220, H = 175;    // au sol
constexpr int HC = 190;            // au plafond (largeur W)
constexpr int WW = 280, HW = 160;  // sur un mur
constexpr double FEET = 12;        // marge entre les pieds et le bord de l'écran
constexpr double CENTER_UP = 36;   // centre du corps, au-dessus des pieds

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

const QColor ORANGE("#D97757");
const QColor ORANGE_DARK("#A9553A");
const QColor ORANGE_LIGHT("#F2A385");
const QColor INK("#2B1D17");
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

enum class State { Idle, Walk, Sleep, Air, Thrown, Drag };
enum class Surface { Floor, Left, Right, Ceiling };

}  // namespace

class Compagnon : public QWidget {
public:
    Compagnon() {
        setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        zFont.setBold(true);
        bubbleFont.setBold(true);

        geo = QApplication::primaryScreen()->availableGeometry();
        x = geo.x() + randint(0, std::max(1, geo.width() - W));
        y = ground();
        stateUntil = now() + 2;
        place();

        timer = new QTimer(this);
        timer->setTimerType(Qt::CoarseTimer);  // laisse le noyau regrouper les réveils
        connect(timer, &QTimer::timeout, this, [this] { tick(); });
        timer->start(1000 / FPS_IDLE);
        QTimer::singleShot(800, this, [this] { say(salut()); });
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
            if (surface != Surface::Floor) {
                // décroché d'un mur : il reprend sa forme « debout », le corps sous le curseur
                setSurface(Surface::Floor);
                dragOffset = QPoint(W / 2, int(H - FEET - CENTER_UP));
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
        p.translate(-W / 2.0, -(H - FEET));
        drawBody(p);
        p.restore();

        if (!bubblePix.isNull()) p.drawPixmap(0, 0, bubblePix);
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
        switch (surface) {
            case Surface::Floor: return {W / 2.0, H - FEET};
            case Surface::Ceiling: return {W / 2.0, FEET};
            case Surface::Left: return {FEET, HW / 2.0};
            case Surface::Right: return {WW - FEET, HW / 2.0};
        }
        return {};
    }
    double angle() const {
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
        return QPointF(winPos()) + anchorLocal() + QTransform().rotate(angle()).map(QPointF(0, -CENTER_UP));
    }

    void place() {
        QRect r(winPos(), winSize());
        if (r != geometry()) setGeometry(r);  // un déplacement de fenêtre coûte cher au compositeur
    }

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
        applyRate();
    }

    // Choisit la cadence du timer selon ce qu'il fait : inutile de redessiner
    // 40 fois par seconde un perso qui dort.
    void applyRate() {
        if (!timer) return;
        int fps = FPS_IDLE;
        if (state == State::Drag || state == State::Air || state == State::Thrown || !onGround() || vy < 0)
            fps = FPS;
        else if (state == State::Walk)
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
            if (r < 0.35) {
                walkTo(uniform(left(), right()), false);
            } else if (r < 0.47) {
                if (climbEnabled)
                    walkToCorner();
                else
                    walkTo(uniform(left(), right()), false);
            } else if (r < 0.62) {
                setState(State::Idle, uniform(2, 5));
            } else if (r < 0.72) {
                setState(State::Sleep, uniform(6, 14));
                say("Petite sieste...", 2);
            } else if (r < 0.85) {
                jump();
            } else {
                setState(State::Idle, 3);
                say(choice(PHRASES));
            }
        } else {
            const QStringList &ici = surface == Surface::Ceiling ? PHRASES_PLAFOND : PHRASES_MUR;
            if (r < 0.28) {
                walkTo(uniform(uMin(), uMax()), false);
            } else if (r < 0.55) {
                walkToCorner();
            } else if (r < 0.65) {
                letGo();
            } else if (r < 0.80) {
                setState(State::Idle, uniform(2, 4));
            } else if (r < 0.88) {
                setState(State::Sleep, uniform(5, 10));
                say(surface == Surface::Ceiling ? "Je dors comme une chauve-souris..." : "Petite sieste verticale...", 2);
            } else {
                setState(State::Idle, 3);
                say(random01() < 0.6 ? choice(ici) : choice(PHRASES));
            }
        }
    }

    // Arrivé au bout d'un bord : il tourne le coin et continue sur le suivant.
    void turnCorner() {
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
        squash = 0.35;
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
        surface = Surface::Floor;
        x = std::clamp(c.x() - W / 2.0, left(), right());
        y = std::min(c.y() - (H - FEET - CENTER_UP), ground() - 1);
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
        } else {
            phase *= std::pow(0.9, k);
        }

        if (n > stateUntil && !follow) {
            if (state == State::Sleep) say("Mmh... j'ai bien dormi !", 2.5);
            chooseNext();
        }

        place();
        update();
        applyRate();
    }

    void showMenu(const QPoint &p) {
        QMenu m;
        QAction *aTalk = m.addAction("Dis quelque chose");
        QAction *aJump = m.addAction("Saute !");
        QAction *aClimb = m.addAction(surface == Surface::Floor ? "Grimpe au mur !" : "Redescends !");
        QAction *aSleep = m.addAction("Fais dodo");
        m.addSeparator();
        QAction *aFollow = m.addAction("Suis ma souris");
        aFollow->setCheckable(true);
        aFollow->setChecked(follow);
        QAction *aWalls = m.addAction("Se balade sur le contour de l'écran");
        aWalls->setCheckable(true);
        aWalls->setChecked(climbEnabled);
        m.addSeparator();
        QAction *aQuit = m.addAction("Au revoir");
        aJump->setEnabled(surface == Surface::Floor);

        QAction *a = m.exec(p);
        if (a == aTalk) {
            say(choice(PHRASES));
        } else if (a == aJump) {
            jump(17);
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
            if (climbEnabled) {
                say("Je vais explorer les bords !", 2);
            } else {
                cornerOnArrive = false;
                if (surface != Surface::Floor) letGo(false);
                say("D'accord, je reste par terre.", 2);
            }
        } else if (a == aQuit) {
            say("À plus tard !", 5);
            QTimer::singleShot(1200, qApp, &QApplication::quit);
        }
    }

    // Le perso, dans son repère « debout » (pieds en (W/2, H - FEET)).
    void drawBody(QPainter &p) {
        const double cx = W / 2.0;
        const double base = H - FEET;  // niveau des pieds
        const bool walking = state == State::Walk;
        const bool dragged = state == State::Drag;
        const bool sleeping = state == State::Sleep;
        const bool airborne = !onGround() && !dragged;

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

        const double legsH = 10;
        double bodyBottom = base - legsH - bob;
        QRectF body(cx - bw / 2, bodyBottom - bh, bw, bh);

        // ombre
        if (!dragged && !airborne) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, 50));
            p.drawEllipse(QRectF(cx - 34, base - 4, 68, 9));
        }

        // pattes
        p.setPen(Qt::NoPen);
        p.setBrush(ORANGE_DARK);
        const double legX[4] = {-22, -8, 8, 22};
        for (int i = 0; i < 4; ++i) {
            double ph = phase + (i % 2) * M_PI;
            double off = walking ? std::sin(ph) * 4 : 0;
            double lift = walking ? std::max(0.0, std::sin(ph)) * 3 : 0;
            double ly = bodyBottom - 2;
            double lh = legsH + 2 - lift;
            if (dragged) {  // pattes qui pendouillent
                off = std::sin(t * 0.3 + i) * 3;
                lh += 5;
            }
            if (airborne) lh -= 3;
            p.drawRoundedRect(QRectF(cx + legX[i] + off - 4, ly, 8, lh), 3, 3);
        }

        // antenne en étoile
        double top = body.top();
        double wig = std::sin(t * 0.15) * (sleeping ? 1 : 6);
        double sx = cx + wig * 0.5 + facing * 4, sy = top - 14;
        p.setPen(QPen(ORANGE_DARK, 3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(cx + facing * 4, top + 4), QPointF(sx, sy));
        drawStar(p, sx, sy - 2, 7 + std::sin(t * 0.2) * 1.2, t * 0.04);

        // corps
        QPainterPath path;
        path.addRoundedRect(body, 24, 24);
        p.setPen(QPen(ORANGE_DARK, 2.5));
        p.setBrush(ORANGE);
        p.drawPath(path);
        // reflet
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 60));
        p.drawEllipse(QRectF(body.left() + 10, body.top() + 6, 18, 10));

        // visage
        double fx = cx + facing * 5;
        double ey = body.top() + bh * 0.45;
        p.setBrush(BLUSH);
        p.drawEllipse(QRectF(fx - 25, ey + 6, 10, 6));
        p.drawEllipse(QRectF(fx + 15, ey + 6, 10, 6));

        const double eyes[2] = {-11, 11};
        p.setBrush(INK);
        if (sleeping || (blink > 0 && !dragged)) {
            p.setPen(QPen(INK, 2.5, Qt::SolidLine, Qt::RoundCap));
            for (double ex : eyes) p.drawLine(QPointF(fx + ex - 4, ey), QPointF(fx + ex + 4, ey));
        } else if (dragged) {
            p.setPen(QPen(INK, 2));
            p.setBrush(Qt::white);
            for (double ex : eyes) p.drawEllipse(QPointF(fx + ex, ey), 6, 6);
            p.setBrush(INK);
            for (double ex : eyes) p.drawEllipse(QPointF(fx + ex, ey + 1), 2.5, 2.5);
        } else {
            p.setPen(Qt::NoPen);
            for (double ex : eyes) p.drawEllipse(QRectF(fx + ex - 3.5, ey - 5, 7, 10));
            p.setBrush(Qt::white);
            for (double ex : eyes) p.drawEllipse(QRectF(fx + ex - 1 + facing, ey - 3.5, 3, 3));
        }

        // bouche
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(INK, 2, Qt::SolidLine, Qt::RoundCap));
        double my = ey + 10;
        if (dragged || airborne) {
            p.setBrush(INK);
            p.drawEllipse(QRectF(fx - 4, my - 2, 8, 8));
        } else if (sleeping) {
            p.drawLine(QPointF(fx - 3, my + 1), QPointF(fx + 3, my + 1));
        } else {
            QPainterPath mouth;
            mouth.moveTo(fx - 5, my);
            mouth.quadTo(fx, my + 5, fx + 5, my);
            p.drawPath(mouth);
        }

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
    }

    void drawStar(QPainter &p, double sx, double sy, double r, double rot) {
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
        p.setPen(QPen(ORANGE_DARK, 1.5));
        p.setBrush(ORANGE_LIGHT);
        p.drawPath(path);
    }

    // Dessine la bulle (toujours à l'endroit) dans une image de la taille de la fenêtre,
    // une seule fois par phrase ou par changement de bord.
    void layoutBubble() {
        const QSize ws = winSize();
        const bool wall = surface == Surface::Left || surface == Surface::Right;
        const double bodyDepth = 108;  // distance pieds -> bout de l'antenne + marge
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
                double by = std::max(2.0, (H - FEET - 10 - 52 - 30) - bh);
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

    std::optional<QPoint> dragOffset;
    QPoint pressPos;
    std::vector<std::pair<double, QPoint>> lastMouse;
};

int main(int argc, char *argv[]) {
    // Sous Wayland, une fenêtre ne peut pas choisir sa position : on passe par XWayland.
    if (std::getenv("WAYLAND_DISPLAY") && !std::getenv("QT_QPA_PLATFORM")) setenv("QT_QPA_PLATFORM", "xcb", 1);

    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    Compagnon c;
    c.show();
    return app.exec();
}
