// macOS : réglages Cocoa des fenêtres du compagnon.
#include <QWidget>
#import <AppKit/AppKit.h>

namespace {
NSWindow *nsWindow(WId win) {
    NSView *v = reinterpret_cast<NSView *>(win);
    return v ? v.window : nil;
}
}  // namespace

// Visible sur tous les bureaux (Spaces), au-dessus des applis en plein écran,
// hors du cycle Cmd-` et sans ombre.
void macSetupWindow(WId win, bool) {
    NSWindow *w = nsWindow(win);
    if (!w) return;
    w.hidesOnDeactivate = NO;
    w.hasShadow = NO;
    w.level = NSFloatingWindowLevel;
    w.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorStationary |
                           NSWindowCollectionBehaviorIgnoresCycle | NSWindowCollectionBehaviorFullScreenAuxiliary;
}

// La fenêtre laisse passer la souris vers les fenêtres en dessous.
void macSetIgnoresMouse(WId win, bool ignore) {
    NSWindow *w = nsWindow(win);
    if (w && w.ignoresMouseEvents != ignore) w.ignoresMouseEvents = ignore;
}
