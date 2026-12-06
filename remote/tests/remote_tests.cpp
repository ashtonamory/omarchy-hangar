// Hangar Remote's tests. The Remote ones drive the real hangar-session through
// a stand-in for ssh that runs the command here, against a private tmux
// server and a stand-in agent (cat), so nothing touches the real sessions.

#include <QDir>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "ansi.h"
#include "remote.h"
#include "theme.h"

class RemoteTests : public QObject {
    Q_OBJECT

    QTemporaryDir tmp;
    QString projectA, projectB;

    void writeFile(const QString &path, const QByteArray &data, bool executable = false) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(data);
        f.close();
        if (executable)
            f.setPermissions(f.permissions() | QFile::ExeOwner | QFile::ExeUser);
    }

    QString settings(const QString &host) {
        const QString path = tmp.filePath("config.json");
        const QString session = QFINDTESTDATA("../../hangar-session");
        writeFile(path, QStringLiteral(R"({"host": "%1", "command": "%2"})").arg(host, session).toUtf8());
        return path;
    }

    QString fakeSsh() {
        // Drops ssh's options and host, then runs the remote line in bash,
        // as sshd would.
        const QString path = tmp.filePath("bin/ssh");
        writeFile(path, R"(#!/bin/bash
while (($#)); do
  case $1 in
    -o) shift 2 ;;
    -t) shift ;;
    --) shift; break ;;
    *) host=$1; shift ;;
  esac
done
[[ $host == unreachable ]] && { echo "ssh: connect to host unreachable port 22: Connection timed out" >&2; exit 255; }
exec bash -c "$1"
)", true);
        return path;
    }

private slots:
    void initTestCase() {
        QVERIFY(tmp.isValid());
        projectA = tmp.filePath("roots/alpha");
        projectB = tmp.filePath("roots/has space");
        QDir().mkpath(projectA);
        QDir().mkpath(projectB);
        writeFile(tmp.filePath("cfg/omarchy/hangar.json"),
                  QStringLiteral(R"({"roots": ["%1"]})").arg(tmp.filePath("roots")).toUtf8());
        qputenv("XDG_CONFIG_HOME", tmp.filePath("cfg").toUtf8());
        qputenv("TMUX_TMPDIR", tmp.path().toUtf8());
        qunsetenv("TMUX");
        qputenv("HANGAR_SESSION_AGENT", "cat");
        qputenv("XDG_RUNTIME_DIR", tmp.path().toUtf8());
        QCoreApplication::setOrganizationName("hangar-remote");
        QCoreApplication::setApplicationName("hangar-remote");
    }

    void cleanupTestCase() {
        QProcess::execute("tmux", {"kill-server"});
    }

    void ansiColoursAndEscaping() {
        Ansi::Palette p = Ansi::fromTheme({});
        const QString html = Ansi::toHtml("\x1b[1;38;2;255;0;0mred\x1b[0m <b>&\x1b]8;;http://x\x1b\\link\x1b]8;;\x1b\\", p);
        QVERIFY(html.contains("color:#ff0000"));
        QVERIFY(html.contains("font-weight:bold"));
        QVERIFY(html.contains("&lt;b&gt;&amp;"));
        QVERIFY(!html.contains("http://x"));
        QVERIFY(html.contains("link"));
        QCOMPARE(Ansi::toPlain("\x1b[38;5;153m\xe2\x9d\xaf No\x1b[39m"), QString::fromUtf8("\xe2\x9d\xaf No"));
    }

    void shellQuoting() {
        QCOMPARE(Remote::shellQuote("/home/a/Projects/x"), QString("/home/a/Projects/x"));
        QCOMPARE(Remote::shellQuote("has space"), QString("'has space'"));
        QCOMPARE(Remote::shellQuote("it's; rm -rf ~"), QString("'it'\\''s; rm -rf ~'"));
    }

    void listsOpensTypesAndEnds() {
        Theme theme(tmp.filePath("no-theme"));
        Remote remote(&theme, settings("computer"), fakeSsh());
        QVERIFY(remote.configured());

        QSignalSpy listed(&remote, &Remote::projectsChanged);
        remote.refresh();
        QVERIFY(listed.wait(10000));
        QCOMPARE(remote.error(), QString());
        QCOMPARE(remote.projects().size(), 2);

        QSignalSpy opened(&remote, &Remote::opened);
        remote.open(projectB, "has space");
        QVERIFY(opened.wait(10000));
        QCOMPARE(remote.currentName(), QString("has space"));
        QVERIFY(remote.live());

        // A refresh now marks it live, as the desk's panel does.
        remote.refresh();
        QVERIFY(listed.wait(10000));
        bool live = false;
        for (const QVariant &v : remote.projects())
            if (v.toMap().value("path") == projectB)
                live = v.toMap().value("live").toBool();
        QVERIFY(live);

        // The stand-in agent (cat) echoes what is typed back onto the screen.
        remote.setViewport(40, 12);
        remote.send("hello from the phone", true);
        QTRY_VERIFY_WITH_TIMEOUT(remote.screenText().contains("hello from the phone"), 10000);
        QVERIFY(remote.screenHtml().startsWith("<pre"));

        // Keys outside the allowed set are refused on the computer.
        remote.press({"rm"});
        QTRY_VERIFY_WITH_TIMEOUT(remote.error().contains("key not allowed"), 10000);

        // Control+C ends cat, so the session goes and the phone hears of it.
        QSignalSpy ended(&remote, &Remote::ended);
        remote.press({"C-c"});
        remote.setPolling(true);
        QVERIFY(ended.wait(10000));
        QVERIFY(!remote.live());
    }

    void listsAndEndsSessions() {
        Theme theme(tmp.filePath("no-theme"));
        Remote remote(&theme, settings("computer"), fakeSsh());
        QSignalSpy opened(&remote, &Remote::opened);
        remote.open(projectA, "alpha");
        QVERIFY(opened.wait(10000));
        remote.close();

        QSignalSpy sessions(&remote, &Remote::sessionsChanged);
        QTRY_COMPARE_WITH_TIMEOUT(remote.sessions().size(), 1, 10000);
        const QVariantMap s = remote.sessions().first().toMap();
        QCOMPARE(s.value("name").toString(), QString("alpha"));
        QCOMPARE(s.value("status").toString(), QString("idle"));
        QCOMPARE(s.value("attached").toInt(), 0);

        // Once the phone has left it (a last screen read can land just
        // after), nobody is on it.
        QTRY_VERIFY_WITH_TIMEOUT((remote.refreshSessions(),
            !remote.sessions().isEmpty() && !remote.sessions().first().toMap().value("phone").toBool()), 10000);

        // Idle and nobody on it, so End idle takes it.
        remote.endIdle();
        QTRY_COMPARE_WITH_TIMEOUT(remote.sessions().size(), 0, 10000);

        // A session opened here is ended by path.
        remote.open(projectB, "has space");
        QVERIFY(opened.wait(10000));
        QTRY_COMPARE_WITH_TIMEOUT((remote.refreshSessions(), remote.sessions().size()), 1, 10000);
        remote.endSession(projectB);
        QCOMPARE(remote.currentPath(), QString());
        QTRY_COMPARE_WITH_TIMEOUT(remote.sessions().size(), 0, 10000);
    }

    void refusesFoldersOutsideTheRoots() {
        Theme theme(tmp.filePath("no-theme"));
        Remote remote(&theme, settings("computer"), fakeSsh());
        QSignalSpy errors(&remote, &Remote::errorChanged);
        remote.open(tmp.path(), "outside");
        QVERIFY(errors.wait(10000));
        QVERIFY2(remote.error().contains("not a Hangar project"), qPrintable(remote.error()));
        QCOMPARE(remote.currentPath(), QString());
    }

    void explainsAnUnreachableComputer() {
        Theme theme(tmp.filePath("no-theme"));
        Remote remote(&theme, settings("unreachable"), fakeSsh());
        QSignalSpy errors(&remote, &Remote::errorChanged);
        remote.refresh();
        QVERIFY(errors.wait(10000));
        QVERIFY2(remote.error().contains("Tailscale"), qPrintable(remote.error()));
    }

    void notSetUp() {
        Theme theme(tmp.filePath("no-theme"));
        Remote remote(&theme, tmp.filePath("missing.json"), fakeSsh());
        QVERIFY(!remote.configured());
    }

    // The real window loads, lists, and opens a session without QML errors.
    void windowLoads() {
        QQuickStyle::setStyle("Material");
        Theme theme(tmp.filePath("no-theme"));
        Remote remote(&theme, settings("computer"), fakeSsh());
        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &list) {
            for (const auto &e : list) warnings << e.toString();
        });
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("remote", &remote);
        engine.load(QUrl("qrc:/Main.qml"));
        QCOMPARE(engine.rootObjects().size(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(remote.projects().size(), 2, 10000);
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        const QString shot = qEnvironmentVariable("HANGAR_REMOTE_SCREENSHOT");
        if (!shot.isEmpty()) {
            QTest::qWait(500);
            window->grabWindow().save(QString(shot).replace(".png", "-nosessions.png"));
        }
        // A session already running elsewhere shows on home as a card.
        QProcess::execute(QFINDTESTDATA("../../hangar-session"), {"start", projectB});
        remote.refresh();
        QTRY_COMPARE_WITH_TIMEOUT(remote.sessions().size(), 1, 10000);
        if (!shot.isEmpty()) {
            QTest::qWait(800);
            window->grabWindow().save(QString(shot).replace(".png", "-home.png"));
        }
        QSignalSpy opened(&remote, &Remote::opened);
        remote.open(projectA, "alpha");
        QVERIFY(opened.wait(10000));
        QTRY_VERIFY_WITH_TIMEOUT(!remote.screenHtml().isEmpty(), 10000);
        if (!shot.isEmpty()) {
            remote.send("Fix the failing test in the parser", false);
            QTest::qWait(1500);
            window->grabWindow().save(shot);
        }
        remote.stop();
        QProcess::execute(QFINDTESTDATA("../../hangar-session"), {"stop", projectB});
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};

QTEST_MAIN(RemoteTests)
#include "remote_tests.moc"
