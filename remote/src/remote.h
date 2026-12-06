#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>
#include <functional>

#include "ansi.h"

class Theme;

// Hangar Remote's link to the computer: everything goes through
// `ssh <host> hangar-session …` on one shared connection (ControlMaster), so
// each call after the first costs a round trip and no new handshake.
//
// Settings: ~/.config/hangar-remote/config.json
//   { "host": "ashton@omarchy",
//     "command": ".config/omarchy/plugins/ashton.hangar/hangar-session" }
class Remote : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString host READ host NOTIFY settingsChanged)
    Q_PROPERTY(bool configured READ configured NOTIFY settingsChanged)
    Q_PROPERTY(QString configPath READ configPath CONSTANT)
    Q_PROPERTY(QVariantList projects READ projects NOTIFY projectsChanged)
    Q_PROPERTY(QVariantList sessions READ sessions NOTIFY sessionsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY currentChanged)
    Q_PROPERTY(QString currentName READ currentName NOTIFY currentChanged)
    Q_PROPERTY(bool opening READ opening NOTIFY openingChanged)
    Q_PROPERTY(bool live READ live NOTIFY screenChanged)
    Q_PROPERTY(QString screenHtml READ screenHtml NOTIFY screenChanged)
    Q_PROPERTY(QString screenText READ screenText NOTIFY screenChanged)
    Q_PROPERTY(bool polling READ polling WRITE setPolling NOTIFY pollingChanged)

public:
    // Tests pass their own settings file and an ssh stand-in.
    explicit Remote(Theme *theme, const QString &configPath = {}, const QString &ssh = {}, QObject *parent = nullptr);
    ~Remote() override;

    QString host() const { return m_host; }
    bool configured() const { return !m_host.isEmpty(); }
    QString configPath() const { return m_configPath; }
    QVariantList projects() const { return m_projects; }
    QVariantList sessions() const { return m_sessions; }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }
    QString currentPath() const { return m_currentPath; }
    QString currentName() const { return m_currentName; }
    bool opening() const { return m_opening; }
    bool live() const { return m_live; }
    QString screenHtml() const { return m_screenHtml; }
    QString screenText() const { return m_screenText; }
    bool polling() const { return m_polling; }
    void setPolling(bool on);

    // The words a remote shell reads back as exactly these arguments.
    static QString shellQuote(const QString &word);

    Q_INVOKABLE void reloadSettings();
    Q_INVOKABLE void refresh();
    // The live sessions only, quietly: the home screen asks every few seconds.
    Q_INVOKABLE void refreshSessions();
    // Ends a project's session, open or not.
    Q_INVOKABLE void endSession(const QString &path);
    // Ends every idle session nobody is on (no terminal attached, not open here).
    Q_INVOKABLE void endIdle();
    Q_INVOKABLE void open(const QString &path, const QString &name);
    Q_INVOKABLE void close();
    Q_INVOKABLE void press(const QStringList &keys);
    // Types the text into the session; with enter, presses Enter after it.
    Q_INVOKABLE void send(const QString &text, bool enter);
    Q_INVOKABLE void setViewport(int columns, int rows);
    Q_INVOKABLE void stop();
    // A terminal on this device attached to the same session, for when a
    // keyboard is paired.
    Q_INVOKABLE void openTerminal();
    Q_INVOKABLE void toggleDictation();
    // The phone's own on-screen keyboard (Omarchy's), for when typing beats talking.
    Q_INVOKABLE void toggleKeyboard();

signals:
    void settingsChanged();
    void projectsChanged();
    void sessionsChanged();
    void loadingChanged();
    void errorChanged();
    void currentChanged();
    void openingChanged();
    void screenChanged();
    void pollingChanged();
    void opened();
    void ended();

private:
    using Done = std::function<void(int code, const QByteArray &out, const QByteArray &err)>;
    void run(const QStringList &args, const QByteArray &input, Done done, int timeoutMs = 20000);
    QStringList sshArguments() const;
    void setError(const QString &error);
    void leaveCurrent();
    void setLoading(bool on);
    void setOpening(bool on);
    void pollSoon(int ms = 120);
    void poll();
    void applyScreen(const QByteArray &out);
    void sendSize();
    QString describeFailure(int code, const QByteArray &err) const;

    Theme *m_theme;
    QString m_configPath;
    QString m_ssh;
    QString m_host;
    QString m_command;
    QString m_controlPath;
    QVariantList m_projects;
    QVariantList m_sessions;
    bool m_sessionsInFlight = false;
    bool m_sessionsAgain = false;
    bool m_loading = false;
    QString m_error;
    QString m_currentPath;
    QString m_currentName;
    bool m_opening = false;
    bool m_live = false;
    QString m_rawScreen;
    QString m_screenHtml;
    QString m_screenText;
    bool m_polling = false;
    bool m_pollInFlight = false;
    QTimer m_pollTimer;
    QTimer m_soon;
    int m_columns = 0;
    int m_rows = 0;
    int m_sentColumns = 0;
    int m_sentRows = 0;
    int m_generation = 0;   // bumps on open/close, so a late reply for another session is dropped
    QList<QProcess *> m_running;
    QProcess *m_dictation = nullptr;
};
