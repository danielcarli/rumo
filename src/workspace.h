#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVector>
#include <functional>

#include "project.h"

// Programs the workspace runs; tests swap in fakes.
struct WorkspaceTools {
    QString git = "git";
    QString gh;             // empty: look it up on PATH and in mise
    QString terminal;       // empty: uwsm-app and xdg-terminal-exec
};

// The window's model: every project under the root, the open one's
// checklist, and git and CI state, kept fresh by watching the files and
// polling git. Edits go straight to TODO.md, one undo step each, so the file
// stays the only place the work is written down.
class Workspace : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString root READ root CONSTANT)
    Q_PROPERTY(QVariantList projects READ projects NOTIFY projectsChanged)
    Q_PROPERTY(int current READ current WRITE setCurrent NOTIFY currentChanged)
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)
    Q_PROPERTY(QStringList sections READ sections NOTIFY itemsChanged)
    Q_PROPERTY(int totalOpen READ totalOpen NOTIFY projectsChanged)
    Q_PROPERTY(bool ciEnabled READ ciEnabled WRITE setCiEnabled NOTIFY ciEnabledChanged)
    Q_PROPERTY(bool hideDone READ hideDone WRITE setHideDone NOTIFY hideDoneChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)

public:
    explicit Workspace(const QString &root, const QString &settingsFile = {}, const WorkspaceTools &tools = {},
                       QObject *parent = nullptr);

    QString root() const { return m_root; }
    QVariantList projects() const;
    int current() const { return m_current; }
    void setCurrent(int index);
    QVariantList items() const;
    QStringList sections() const;
    int totalOpen() const;
    bool ciEnabled() const { return m_ciEnabled; }
    void setCiEnabled(bool enabled);
    bool hideDone() const { return m_hideDone; }
    void setHideDone(bool hide);
    QString message() const { return m_message; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }

    Q_INVOKABLE bool toggle(int number);
    Q_INVOKABLE bool add(const QString &text, const QString &section = {});
    Q_INVOKABLE bool rename(int number, const QString &text);
    Q_INVOKABLE bool remove(int number);
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE bool createTodo();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void openClaude(int number = 0);
    Q_INVOKABLE void openTodo();
    Q_INVOKABLE void openGitHub();
    Q_INVOKABLE void openCi();
    Q_INVOKABLE void openFolder();
    Q_INVOKABLE void dismissMessage();

    // Waits for every git and gh process in flight; for tests.
    bool waitForIdle(int milliseconds = 10000);

signals:
    void projectsChanged();
    void currentChanged();
    void itemsChanged();
    void ciEnabledChanged();
    void hideDoneChanged();
    void messageChanged();
    void historyChanged();

private:
    struct Step {
        QString path;
        QString before;
        QString after;
    };

    void rescan();
    void rewatch();
    void reloadTodos();
    void refreshGit();
    void refreshCi();
    void refreshGitFor(const QString &path);
    Project *byPath(const QString &path);
    Project *currentProject();
    bool edit(const std::function<QString(const QString &)> &change);
    bool replay(QList<Step> &from, QList<Step> &to, bool forward);
    void setMessage(const QString &message);
    void run(const QString &program, const QStringList &arguments, const QString &directory,
             const std::function<void(int code, const QByteArray &out, const QByteArray &err)> &done);
    bool launch(const QStringList &command);
    QString findTool(const QString &name) const;

    QString m_root;
    WorkspaceTools m_tools;
    QSettings m_settings;
    QVector<Project> m_projects;
    int m_current = -1;
    bool m_ciEnabled = true;
    bool m_hideDone = false;
    QString m_message;
    QList<Step> m_undo, m_redo;
    int m_running = 0;

    QFileSystemWatcher m_watcher;
    QTimer m_todoDebounce, m_gitDebounce, m_scanDebounce, m_gitPoll, m_ciPoll;
};
