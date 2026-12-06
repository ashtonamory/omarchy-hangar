#include "ansi.h"

#include <QStringList>

namespace Ansi {

namespace {

struct Style {
    int fg = -1;        // -1 default, 0–255 indexed, else 0x1000000 | rgb
    int bg = -1;
    bool bold = false;
    bool dim = false;
    bool italic = false;
    bool underline = false;
    bool reverse = false;
    bool operator==(const Style &o) const {
        return fg == o.fg && bg == o.bg && bold == o.bold && dim == o.dim && italic == o.italic
            && underline == o.underline && reverse == o.reverse;
    }
};

constexpr int Rgb = 0x1000000;

QColor indexed(int n, const Palette &p) {
    if (n < 16)
        return p.colors[n];
    if (n < 232) {   // the 6×6×6 cube
        n -= 16;
        auto level = [](int v) { return v ? 55 + v * 40 : 0; };
        return QColor(level(n / 36), level(n / 6 % 6), level(n % 6));
    }
    const int grey = 8 + (n - 232) * 10;
    return QColor(grey, grey, grey);
}

QColor resolve(int c, const QColor &fallback, const Palette &p) {
    if (c < 0)
        return fallback;
    if (c & Rgb)
        return QColor((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff);
    return indexed(c, p);
}

// Applies one SGR parameter list ("1;38;5;153") to the style.
void applySgr(const QString &params, Style &s) {
    const QStringList parts = params.isEmpty() ? QStringList{"0"} : params.split(QChar(';'));
    QList<int> v;
    for (const QString &part : parts)
        v << (part.isEmpty() ? 0 : part.section(QChar(':'), 0, 0).toInt());
    for (int i = 0; i < v.size(); ++i) {
        const int n = v[i];
        if (n == 0) s = Style{};
        else if (n == 1) s.bold = true;
        else if (n == 2) s.dim = true;
        else if (n == 3) s.italic = true;
        else if (n == 4) s.underline = true;
        else if (n == 7) s.reverse = true;
        else if (n == 22) s.bold = s.dim = false;
        else if (n == 23) s.italic = false;
        else if (n == 24) s.underline = false;
        else if (n == 27) s.reverse = false;
        else if (n >= 30 && n <= 37) s.fg = n - 30;
        else if (n == 39) s.fg = -1;
        else if (n >= 40 && n <= 47) s.bg = n - 40;
        else if (n == 49) s.bg = -1;
        else if (n >= 90 && n <= 97) s.fg = n - 90 + 8;
        else if (n >= 100 && n <= 107) s.bg = n - 100 + 8;
        else if (n == 38 || n == 48) {
            int value = -2;
            if (i + 2 < v.size() && v[i + 1] == 5) {
                value = qBound(0, v[i + 2], 255);
                i += 2;
            } else if (i + 4 < v.size() && v[i + 1] == 2) {
                value = Rgb | (qBound(0, v[i + 2], 255) << 16) | (qBound(0, v[i + 3], 255) << 8) | qBound(0, v[i + 4], 255);
                i += 4;
            }
            if (value != -2)
                (n == 38 ? s.fg : s.bg) = value;
        }
    }
}

// Calls text(chunk) for printable runs and sgr(params) for colour changes,
// skipping every other escape sequence.
template <typename Text, typename Sgr>
void scan(const QString &in, Text text, Sgr sgr) {
    const int n = in.size();
    int i = 0, start = 0;
    auto flush = [&](int end) {
        if (end > start)
            text(QStringView(in).mid(start, end - start));
    };
    while (i < n) {
        const QChar c = in[i];
        if (c == QChar(0x1b) && i + 1 < n) {
            flush(i);
            const QChar k = in[i + 1];
            if (k == QChar('[')) {          // CSI … final byte
                int j = i + 2;
                while (j < n && !(in[j].unicode() >= 0x40 && in[j].unicode() <= 0x7e))
                    ++j;
                if (j < n && in[j] == QChar('m'))
                    sgr(in.mid(i + 2, j - i - 2));
                i = j + 1;
            } else if (k == QChar(']') || k == QChar('P') || k == QChar('_') || k == QChar('^')) {
                // OSC / DCS / APC / PM: up to BEL or ST (ESC \).
                int j = i + 2;
                while (j < n && in[j] != QChar(0x07) && !(in[j] == QChar(0x1b) && j + 1 < n && in[j + 1] == QChar('\\')))
                    ++j;
                i = j < n && in[j] == QChar(0x07) ? j + 1 : j + 2;
            } else {
                i += 2;                      // a two-byte escape
            }
            start = i;
        } else if (c.unicode() < 0x20 && c != QChar('\n') && c != QChar('\t')) {
            flush(i);
            start = ++i;
        } else {
            ++i;
        }
    }
    flush(qMin(i, n));
}

QString escape(QStringView chunk) {
    QString out;
    out.reserve(chunk.size());
    for (const QChar c : chunk) {
        if (c == QChar('&')) out += QLatin1String("&amp;");
        else if (c == QChar('<')) out += QLatin1String("&lt;");
        else if (c == QChar('>')) out += QLatin1String("&gt;");
        else if (c == QChar('"')) out += QLatin1String("&quot;");
        else out += c;
    }
    return out;
}

QColor mix(const QColor &a, const QColor &b, double t) {
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

} // namespace

Palette fromTheme(const QHash<QString, QColor> &theme) {
    Palette p;
    auto get = [&](const char *key, const char *fallback) {
        return theme.value(QString::fromLatin1(key), QColor(QString::fromLatin1(fallback)));
    };
    p.foreground = get("foreground", "#e6e6e9");
    p.background = get("background", "#0e0e10");
    const char *names[8] = {"background", "red", "green", "yellow", "blue", "magenta", "cyan", "foreground"};
    const char *fallbacks[8] = {"#0e0e10", "#f7768e", "#9ece6a", "#e0af68", "#7aa2f7", "#bb9af7", "#7dcfff", "#e6e6e9"};
    for (int i = 0; i < 8; ++i) {
        p.colors[i] = get(names[i], fallbacks[i]);
        p.colors[i + 8] = mix(p.colors[i], QColor(Qt::white), .25);
    }
    // Black on the theme's own background would vanish; use its muted grey.
    p.colors[0] = get("muted", "#5c5c66");
    p.colors[8] = mix(p.colors[0], QColor(Qt::white), .2);
    return p;
}

QString toHtml(const QString &screen, const Palette &palette) {
    QString out = QStringLiteral("<pre style=\"margin:0\">");
    Style style;
    Style open;           // the style of the <span> now open
    bool spanOpen = false;
    auto openSpan = [&] {
        if (spanOpen && open == style)
            return;
        if (spanOpen)
            out += QLatin1String("</span>");
        spanOpen = false;
        if (style == Style{})
            return;
        QColor fg = resolve(style.fg, palette.foreground, palette);
        QColor bg = resolve(style.bg, palette.background, palette);
        if (style.bold && style.fg >= 0 && style.fg < 8)
            fg = palette.colors[style.fg + 8];
        if (style.reverse)
            std::swap(fg, bg);
        if (style.dim)
            fg = mix(fg, bg, .4);
        QString css = QStringLiteral("color:%1").arg(fg.name());
        if (style.bg >= 0 || style.reverse)
            css += QStringLiteral(";background-color:%1").arg(bg.name());
        if (style.bold)
            css += QLatin1String(";font-weight:bold");
        if (style.italic)
            css += QLatin1String(";font-style:italic");
        if (style.underline)
            css += QLatin1String(";text-decoration:underline");
        out += QStringLiteral("<span style=\"%1\">").arg(css);
        open = style;
        spanOpen = true;
    };
    scan(screen,
         [&](QStringView chunk) {
             openSpan();
             out += escape(chunk);
         },
         [&](const QString &params) { applySgr(params, style); });
    if (spanOpen)
        out += QLatin1String("</span>");
    out += QLatin1String("</pre>");
    return out;
}

QString toPlain(const QString &screen) {
    QString out;
    scan(screen, [&](QStringView chunk) { out += chunk; }, [](const QString &) {});
    return out;
}

} // namespace Ansi
