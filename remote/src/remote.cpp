#include "remote.h"

#include "theme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QStandardPaths>

namespace {
const QString defaultCommand = QStringLiteral(".config/omarchy/plugins/ashton.hangar/hangar-session");
const char cursorMark = '\x1f';
} // namespace

Remote::Remote(Theme *theme, const QString &configPath, const QString &ssh, QObject *parent)
    : QObject(parent), m_theme(theme),
      m_configPath(!configPath.isEmpty() ? configPath
                                         : QDir::homePath() + QStringLiteral("/.config/hangar-remote/config.json")),
      m_ssh(!ssh.isEmpty() ? ssh : qEnvironmentVariable("HANGAR_REMOTE_SSH", QStringLiteral("ssh"))) {
    // The shared connection's socket lives with the session, so it goes when
    // the phone restarts; %C keeps one per host and user.
    QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (runtime.isEmpty())
        runtime = QDir::tempPath();
    m_controlPath = runtime + QStringLiteral("/hangar-remote-%C");

    // Every 0.8 s while a session is on screen; a key or a send asks sooner.
    m_pollTimer.setInterval(800);
    connect(&m_pollTimer, &QTimer::timeout, this, &Remote::poll);
    m_soon.setSingleShot(true);
    connect(&m_soon, &QTimer::timeout, this, &Remote::poll);
    if (m_theme)
        connect(m_theme, &Theme::changed, this, [this] { applyScreen(m_rawScreen.toUtf8()); });

    reloadSettings();
}

Remote::~Remote() {
    for (QProcess *p : std::as_const(m_running)) {
        p->disconnect();
        p->kill();
        p->waitForFinished(500);
    }
    qDeleteAll(m_running);
}

QString Remote::shellQuote(const QString &word) {
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_./=:@%+,-]+$"));
    if (safe.match(word).hasMatch())
        return word;
    QString quoted = word;
    quoted.replace(QChar('\''), QStringLiteral("'\\''"));
    return QChar('\'') + quoted + QChar('\'');
}

void Remote::reloadSettings() {
    QString host, command = defaultCommand;
    QFile file(m_configPath);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
        host = o.value(QStringLiteral("host")).toString().trimmed();
        const QString c = o.value(QStringLiteral("command")).toString().trimmed();
        if (!c.isEmpty())
            command = c;
    }
    // A host that starts with "-" would be read by ssh as an option.
    if (host.startsWith(QChar('-')))
        host.clear();
    if (host != m_host || command != m_command) {
        m_host = host;
        m_command = command;
        emit settingsChanged();
    }
}

QStringList Remote::sshArguments() const {
    return {QStringLiteral("-o"), QStringLiteral("BatchMode=yes"),
            QStringLiteral("-o"), QStringLiteral("ConnectTimeout=10"),
            // The first connection learns the computer's key; a changed key
            // after that is refused, as ssh always does.
            QStringLiteral("-o"), QStringLiteral("StrictHostKeyChecking=accept-new"),
            QStringLiteral("-o"), QStringLiteral("ControlMaster=auto"),
            QStringLiteral("-o"), QStringLiteral("ControlPath=") + m_controlPath,
            QStringLiteral("-o"), QStringLiteral("ControlPersist=600"),
            QStringLiteral("-o"), QStringLiteral("ServerAliveInterval=15"),
            QStringLiteral("-o"), QStringLiteral("ServerAliveCountMax=2")};
}

void Remote::run(const QStringList &args, const QByteArray &input, Done done, int timeoutMs) {
    if (m_host.isEmpty()) {
        done(255, {}, QByteArrayLiteral("Not set up"));
        return;
    }
    // ssh joins the words after the host into one line for the remote shell,
    // so every argument is quoted; the command itself is the user's own.
    QString line = m_command;
    for (const QString &a : args)
        line += QChar(' ') + shellQuote(a);

    auto *p = new QProcess(this);
    m_running << p;
    auto *timer = new QTimer(p);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, p, &QProcess::kill);
    auto finish = [this, p, done](int code) {
        m_running.removeOne(p);
        const QByteArray out = p->readAllStandardOutput(), err = p->readAllStandardError();
        p->deleteLater();
        done(code, out, err);
    };
    connect(p, &QProcess::finished, this, [finish, p](int code, QProcess::ExitStatus status) {
        if (p->property("done").toBool())
            return;
        p->setProperty("done", true);
        finish(status == QProcess::NormalExit ? code : 255);
    });
    connect(p, &QProcess::errorOccurred, this, [finish, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart || p->property("done").toBool())
            return;
        p->setProperty("done", true);
        finish(127);
    });
    p->start(m_ssh, sshArguments() << m_host << QStringLiteral("--") << line);
    if (!input.isEmpty())
        p->write(input);
    p->closeWriteChannel();
    timer->start(timeoutMs);
}

QString Remote::describeFailure(int code, const QByteArray &err) const {
    const QString text = QString::fromUtf8(err).trimmed();
    if (code == 127 && text.isEmpty())
        return tr("ssh is not installed on this phone.");
    if (text.contains(QLatin1String("Permission denied")))
        return tr("%1 refused this phone's key. Add it to authorized_keys there.").arg(m_host);
    if (text.contains(QLatin1String("Could not resolve")) || text.contains(QLatin1String("Name or service")))
        return tr("Can't find %1. Is Tailscale up?").arg(m_host);
    if (text.contains(QLatin1String("timed out")) || text.contains(QLatin1String("No route")))
        return tr("Can't reach %1. Is it awake, and is Tailscale up?").arg(m_host);
    if (text.contains(QLatin1String("hangar-session:")))
        return text.section(QLatin1String("hangar-session: "), -1).section(QChar('\n'), 0, 0);
    if (code == 127 || text.contains(QLatin1String("No such file")))
        return tr("Hangar isn't installed on %1.").arg(m_host);
    const QString last = text.section(QChar('\n'), -1);
    return last.isEmpty() ? tr("Something went wrong (%1).").arg(code) : last;
}

void Remote::setError(const QString &error) {
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

void Remote::setLoading(bool on) {
    if (on == m_loading)
        return;
    m_loading = on;
    emit loadingChanged();
}

void Remote::setOpening(bool on) {
    if (on == m_opening)
        return;
    m_opening = on;
    emit openingChanged();
}

void Remote::refresh() {
    reloadSettings();
    if (m_loading)
        return;
    if (m_host.isEmpty()) {
        setError({});
        return;
    }
    setLoading(true);
    run({QStringLiteral("list")}, {}, [this](int code, const QByteArray &out, const QByteArray &err) {
        setLoading(false);
        if (code != 0) {
            setError(describeFailure(code, err));
            return;
        }
        const QJsonArray list = QJsonDocument::fromJson(out).array();
        QVariantList projects;
        for (const auto &v : list) {
            const QJsonObject o = v.toObject();
            QVariantMap p;
            p[QStringLiteral("name")] = o.value(QStringLiteral("name")).toString();
            p[QStringLiteral("path")] = o.value(QStringLiteral("path")).toString();
            p[QStringLiteral("branch")] = o.value(QStringLiteral("branch")).toString();
            p[QStringLiteral("changed")] = o.value(QStringLiteral("changed")).toInt();
            p[QStringLiteral("git")] = o.value(QStringLiteral("git")).toBool();
            p[QStringLiteral("live")] = !o.value(QStringLiteral("session")).toString().isEmpty();
            p[QStringLiteral("active")] = o.value(QStringLiteral("active")).toDouble();
            const QJsonObject last = o.value(QStringLiteral("commits")).toArray().first().toObject();
            p[QStringLiteral("lastSubject")] = last.value(QStringLiteral("subject")).toString();
            p[QStringLiteral("lastWhen")] = last.value(QStringLiteral("when")).toString();
            if (!p.value(QStringLiteral("path")).toString().isEmpty())
                projects << p;
        }
        setError({});
        m_projects = projects;
        emit projectsChanged();
        // After the list, not beside it: the first call opens the shared
        // connection, and a second one racing it can fail.
        refreshSessions();
    });
}

void Remote::refreshSessions() {
    if (m_host.isEmpty())
        return;
    // One at a time; one asked for meanwhile runs after it, since what it
    // follows (an End) may have changed the answer.
    if (m_sessionsInFlight) {
        m_sessionsAgain = true;
        return;
    }
    m_sessionsInFlight = true;
    run({QStringLiteral("sessions")}, {}, [this](int code, const QByteArray &out, const QByteArray &) {
        m_sessionsInFlight = false;
        if (m_sessionsAgain) {
            m_sessionsAgain = false;
            refreshSessions();
        }
        if (code != 0)
            return;   // refresh() reports why the computer can't be reached
        const QVariantList sessions = QJsonDocument::fromJson(out).array().toVariantList();
        if (sessions != m_sessions) {
            m_sessions = sessions;
            emit sessionsChanged();
        }
    }, 10000);
}

void Remote::endSession(const QString &path) {
    if (path.isEmpty())
        return;
    // The list refreshes once it's gone, not before.
    if (path == m_currentPath)
        leaveCurrent();
    run({QStringLiteral("stop"), path}, {}, [this](int code, const QByteArray &, const QByteArray &err) {
        if (code != 0 && !QString::fromUtf8(err).contains(QLatin1String("no live session")))
            setError(describeFailure(code, err));
        refresh();
    }, 10000);
}

void Remote::endIdle() {
    run({QStringLiteral("end-idle")}, {}, [this](int code, const QByteArray &, const QByteArray &err) {
        if (code != 0)
            setError(describeFailure(code, err));
        refresh();
    }, 15000);
}

void Remote::open(const QString &path, const QString &name) {
    if (path.isEmpty() || m_opening)
        return;
    ++m_generation;
    const int generation = m_generation;
    setOpening(true);
    setError({});
    run({QStringLiteral("start"), path}, {}, [this, path, name, generation](int code, const QByteArray &, const QByteArray &err) {
        if (generation != m_generation)
            return;
        setOpening(false);
        if (code != 0) {
            setError(describeFailure(code, err));
            return;
        }
        m_currentPath = path;
        m_currentName = name;
        m_rawScreen.clear();
        m_screenHtml.clear();
        m_screenText.clear();
        m_live = true;
        m_sentColumns = m_sentRows = 0;
        emit currentChanged();
        emit screenChanged();
        emit opened();
        sendSize();
        pollSoon(0);
    }, 30000);
}

void Remote::close() {
    leaveCurrent();
    refresh();
}

void Remote::leaveCurrent() {
    // The computer counts the phone as on a session while it reads the
    // screen; say it left, so End idle can take it straight away.
    if (!m_currentPath.isEmpty())
        run({QStringLiteral("left"), m_currentPath}, {}, [](int, const QByteArray &, const QByteArray &) {}, 8000);
    ++m_generation;
    m_currentPath.clear();
    m_currentName.clear();
    m_live = false;
    m_pollInFlight = false;
    emit currentChanged();
    emit screenChanged();
}

void Remote::setPolling(bool on) {
    if (on == m_polling)
        return;
    m_polling = on;
    if (on) {
        m_pollTimer.start();
        pollSoon(0);
    } else {
        m_pollTimer.stop();
    }
    emit pollingChanged();
}

void Remote::pollSoon(int ms) {
    m_soon.start(ms);
}

void Remote::poll() {
    if (m_currentPath.isEmpty() || m_pollInFlight)
        return;
    m_pollInFlight = true;
    const int generation = m_generation;
    run({QStringLiteral("screen"), m_currentPath}, {}, [this, generation](int code, const QByteArray &out, const QByteArray &err) {
        if (generation != m_generation)
            return;
        m_pollInFlight = false;
        if (code == 0) {
            setError({});
            applyScreen(out);
            return;
        }
        // The agent quit on the computer: the session went with it.
        if (QString::fromUtf8(err).contains(QLatin1String("no live session"))) {
            m_live = false;
            emit screenChanged();
            emit ended();
            return;
        }
        setError(describeFailure(code, err));
    }, 8000);
}

void Remote::applyScreen(const QByteArray &out) {
    QString text = QString::fromUtf8(out);
    const int mark = text.lastIndexOf(QChar(cursorMark));
    if (mark >= 0)
        text.truncate(mark);
    while (text.endsWith(QChar('\n')))
        text.chop(1);
    if (text == m_rawScreen && !m_screenHtml.isEmpty())
        return;
    m_rawScreen = text;
    QHash<QString, QColor> colors;
    if (m_theme) {
        const QVariantMap map = m_theme->colors();
        for (auto it = map.begin(); it != map.end(); ++it)
            colors.insert(it.key(), it.value().value<QColor>());
    }
    m_screenHtml = Ansi::toHtml(text, Ansi::fromTheme(colors));
    m_screenText = Ansi::toPlain(text);
    emit screenChanged();
}

void Remote::press(const QStringList &keys) {
    if (m_currentPath.isEmpty() || keys.isEmpty())
        return;
    const int generation = m_generation;
    run(QStringList{QStringLiteral("keys"), m_currentPath} + keys, {},
        [this, generation](int code, const QByteArray &, const QByteArray &err) {
            if (generation != m_generation)
                return;
            if (code != 0)
                setError(describeFailure(code, err));
            pollSoon();
        }, 8000);
}

void Remote::send(const QString &text, bool enter) {
    if (m_currentPath.isEmpty())
        return;
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        if (enter)
            press({QStringLiteral("Enter")});
        return;
    }
    const int generation = m_generation;
    run({QStringLiteral("type"), m_currentPath}, trimmed.toUtf8(),
        [this, enter, generation](int code, const QByteArray &, const QByteArray &err) {
            if (generation != m_generation)
                return;
            if (code != 0) {
                setError(describeFailure(code, err));
                return;
            }
            if (enter)
                press({QStringLiteral("Enter")});
            else
                pollSoon();
        }, 15000);
}

void Remote::setViewport(int columns, int rows) {
    m_columns = columns;
    m_rows = rows;
    sendSize();
}

void Remote::sendSize() {
    if (m_currentPath.isEmpty() || m_columns < 20 || m_rows < 8)
        return;
    if (m_columns == m_sentColumns && m_rows == m_sentRows)
        return;
    m_sentColumns = m_columns;
    m_sentRows = m_rows;
    const int generation = m_generation;
    run({QStringLiteral("size"), m_currentPath, QString::number(m_columns), QString::number(m_rows)}, {},
        [this, generation](int, const QByteArray &, const QByteArray &) {
            if (generation == m_generation)
                pollSoon(250);
        }, 8000);
}

void Remote::stop() {
    endSession(m_currentPath);
}

void Remote::openTerminal() {
    if (m_currentPath.isEmpty() || m_host.isEmpty())
        return;
    QString line = m_command + QStringLiteral(" attach ") + shellQuote(m_currentPath);
    QStringList args{QStringLiteral("-e"), m_ssh};
    args << sshArguments() << QStringLiteral("-t") << m_host << QStringLiteral("--") << line;
    QProcess::startDetached(QStringLiteral("foot"), args);
}

void Remote::toggleDictation() {
    // Omarchy's own dictation (Superwhisper on the 5s) types into whatever
    // has focus, which is the message box while it is open.
    QProcess::startDetached(QStringLiteral("omarchy-dictation"), {QStringLiteral("toggle")});
}

void Remote::toggleKeyboard() {
    QProcess::startDetached(QStringLiteral("omarchy-keyboard"), {QStringLiteral("toggle")});
}
