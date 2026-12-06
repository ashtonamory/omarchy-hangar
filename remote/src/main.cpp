// hangar-remote: Hangar on a phone. Lists the projects on your computer, and
// opens each one's shared agent session (hangar-session, in tmux) with big
// keys and a box to dictate into, over ssh.

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "remote.h"
#include "theme.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("hangar-remote");
    app.setOrganizationName("hangar-remote");   // settings: ~/.config/hangar-remote/hangar-remote.conf
    app.setApplicationVersion("0.1.0");
    // Matches the window to hangar-remote.desktop, for the launcher's icon.
    app.setDesktopFileName("hangar-remote");
    app.setWindowIcon(QIcon::fromTheme("hangar-remote", QIcon(":/hangar-remote.svg")));

    QQuickStyle::setStyle("Material");

    Theme theme;
    Remote remote(&theme);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("remote", &remote);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
