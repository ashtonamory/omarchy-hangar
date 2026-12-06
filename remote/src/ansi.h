#pragma once

#include <QColor>
#include <QHash>
#include <QString>

// Turns a tmux screen (`capture-pane -e`: text with SGR colour escapes) into
// the rich text QML's Text shows. Only colour and weight survive: OSC links,
// cursor moves and every other escape are dropped. Everything else on the
// screen came from the computer, so it is escaped and shown as text only.
namespace Ansi {

struct Palette {
    QColor foreground;
    QColor background;
    // The 16 terminal colours, 0–7 then the bright 8–15.
    QColor colors[16];
};

// A palette from the Omarchy theme's named colours (red, green, …), the
// bright ones a step lighter, for the screen to match the rest of the app.
Palette fromTheme(const QHash<QString, QColor> &theme);

// The screen as an HTML <pre> block. Lines are kept as tmux sent them.
QString toHtml(const QString &screen, const Palette &palette);

// The text alone, without any escapes.
QString toPlain(const QString &screen);

} // namespace Ansi
