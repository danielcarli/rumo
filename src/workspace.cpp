#include "workspace.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QUrl>

Workspace::Workspace(const QString &root, const QString &settingsFile, const WorkspaceTools &tools, QObject *parent)
    : QObject(parent),
      m_root(QDir(root).absolutePath()),
      m_tools(tools),
      m_settings(settingsFile.isEmpty() ? QDir::homePath() + "/.config/rumo/rumo.conf" : settingsFile,
                 QSettings::IniFormat) {
    m_ciEnabled = m_settings.value("ci/enabled", true).toBool();
    m_hideDone = m_settings.value("view/hideDone", false).toBool();

    // A save from an editor or an agent touches the file, its directory, or
    // both, often several times in a row; one reload after it settles is
    // enough.
    m_todoDebounce.setSingleShot(true);
    m_todoDebounce.setInterval(150);
    connect(&m_todoDebounce, &QTimer::timeout, this, &Workspace::reloadTodos);
    m_gitDebounce.setSingleShot(true);
    m_gitDebounce.setInterval(800);
    connect(&m_gitDebounce, &QTimer::timeout, this, &Workspace::refreshGit);
    m_scanDebounce.setSingleShot(true);
    m_scanDebounce.setInterval(300);
    connect(&m_scanDebounce, &QTimer::timeout, this, &Workspace::rescan);

    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_todoDebounce.start(); });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &path) {
        if (path == m_root)
            m_scanDebounce.start();
        m_todoDebounce.start();
        m_gitDebounce.start();
    });

    // git notices edits the watcher cannot see (files in subdirectories, a
    // push from a terminal), so it is also asked every half minute. CI moves
    // slower and costs a GitHub request per project.
    m_gitPoll.setInterval(30000);
    connect(&m_gitPoll, &QTimer::timeout, this, &Workspace::refreshGit);
    m_gitPoll.start();
    m_ciPoll.setInterval(120000);
    connect(&m_ciPoll, &QTimer::timeout, this, &Workspace::refreshCi);

    rescan();
    if (m_ciEnabled) {
        m_ciPoll.start();
        refreshCi();
    }
}

QVariantList Workspace::projects() const {
    QVariantList list;
    for (const auto &p : m_projects) {
        list << QVariantMap{
            {"name", p.name},
            {"path", p.path},
            {"hasTodo", p.hasTodo},
            {"open", p.todo.openCount()},
            {"done", p.todo.doneCount()},
            {"gitKnown", p.git.known},
            {"gitError", p.git.error},
            {"branch", p.git.branch},
            {"upstream", p.git.upstream},
            {"ahead", p.git.ahead},
            {"behind", p.git.behind},
            {"changes", p.git.changes},
            {"lastSubject", p.git.lastSubject},
            {"lastTime", p.git.lastTime},
            {"github", p.githubUrl()},
            // Before gh has answered: "none" off GitHub, "loading" on it.
            {"ciState", !m_ciEnabled ? QString("off")
                        : p.ci.state != "off" ? p.ci.state
                        : p.githubUrl().isEmpty() ? QString("none") : QString("loading")},
            {"ciWorkflow", p.ci.workflow},
            {"ciTitle", p.ci.title},
            {"ciBranch", p.ci.branch},
            {"ciUrl", p.ci.url},
            {"ciMessage", p.ci.message},
        };
    }
    return list;
}

void Workspace::setCurrent(int index) {
    if (index < -1 || index >= m_projects.size() || index == m_current)
        return;
    m_current = index;
    emit currentChanged();
    emit itemsChanged();
}

QVariantList Workspace::items() const {
    QVariantList rows;
    if (m_current < 0)
        return rows;
    const auto &todo = m_projects[m_current].todo;
    QString section = QStringLiteral("\x01");
    for (const auto &item : todo.items) {
        if (item.section != section) {
            section = item.section;
            if (!section.isEmpty())
                rows << QVariantMap{{"kind", "section"}, {"text", section}};
        }
        rows << QVariantMap{
            {"kind", "item"},
            {"number", item.number},
            {"text", item.text},
            {"done", item.done},
            {"depth", item.depth},
            {"section", item.section},
        };
    }
    return rows;
}

QStringList Workspace::sections() const {
    return m_current < 0 ? QStringList() : m_projects[m_current].todo.sections;
}

int Workspace::totalOpen() const {
    int total = 0;
    for (const auto &p : m_projects)
        total += p.todo.openCount();
    return total;
}

void Workspace::setCiEnabled(bool enabled) {
    if (enabled == m_ciEnabled)
        return;
    m_ciEnabled = enabled;
    m_settings.setValue("ci/enabled", enabled);
    m_settings.sync();
    if (enabled) {
        m_ciPoll.start();
        refreshCi();
    } else {
        m_ciPoll.stop();
        for (auto &p : m_projects)
            p.ci = CiState();
    }
    emit ciEnabledChanged();
    emit projectsChanged();
}

void Workspace::setHideDone(bool hide) {
    if (hide == m_hideDone)
        return;
    m_hideDone = hide;
    m_settings.setValue("view/hideDone", hide);
    m_settings.sync();
    emit hideDoneChanged();
}

void Workspace::rescan() {
    const QString selected = m_current >= 0 ? m_projects[m_current].path : QString();
    QVector<Project> next;
    for (const QString &path : Projects::scan(m_root)) {
        if (Project *existing = byPath(path)) {
            next << *existing;
            Projects::reloadTodo(next.last());
        } else {
            next << Projects::load(path);
        }
    }
    m_projects = next;

    int index = -1;
    for (int i = 0; i < m_projects.size(); ++i)
        if (m_projects[i].path == selected)
            index = i;
    if (index < 0 && !m_projects.isEmpty())
        index = 0;
    m_current = index;
    rewatch();
    emit projectsChanged();
    emit currentChanged();
    emit itemsChanged();
    refreshGit();
}

void Workspace::rewatch() {
    const auto watched = m_watcher.files() + m_watcher.directories();
    if (!watched.isEmpty())
        m_watcher.removePaths(watched);
    // Saving usually replaces TODO.md, which drops it from the watch, so the
    // project directory is watched too and everything re-armed on reload.
    QStringList paths{m_root};
    for (const auto &p : m_projects) {
        paths << p.path << p.path + "/.git";
        if (p.hasTodo)
            paths << p.todoPath();
    }
    for (const auto &path : paths)
        if (QFileInfo::exists(path))
            m_watcher.addPath(path);
}

void Workspace::reloadTodos() {
    bool changed = false;
    for (auto &p : m_projects)
        changed = Projects::reloadTodo(p) || changed;
    rewatch();
    if (!changed)
        return;
    emit projectsChanged();
    emit itemsChanged();
}

Project *Workspace::byPath(const QString &path) {
    for (auto &p : m_projects)
        if (p.path == path)
            return &p;
    return nullptr;
}

Project *Workspace::currentProject() { return m_current < 0 ? nullptr : &m_projects[m_current]; }

void Workspace::refresh() {
    rescan();
    refreshCi();
}

void Workspace::refreshGit() {
    for (const auto &p : m_projects)
        refreshGitFor(p.path);
}

void Workspace::refreshGitFor(const QString &path) {
    run(m_tools.git, Projects::statusArguments(), path, [this, path](int code, const QByteArray &out, const QByteArray &err) {
        Project *p = byPath(path);
        if (!p)
            return;
        if (code == 0) {
            Projects::parseStatus(out, p->git);
        } else {
            p->git.known = true;
            p->git.error = code < 0 ? tr("git is not installed") : QString::fromUtf8(err).trimmed().section('\n', 0, 0);
        }
        emit projectsChanged();
    });
    run(m_tools.git, Projects::lastCommitArguments(), path, [this, path](int code, const QByteArray &out, const QByteArray &) {
        if (Project *p = byPath(path); p && code == 0) {
            Projects::parseLastCommit(out, p->git);
            emit projectsChanged();
        }
    });
    run(m_tools.git, Projects::remoteArguments(), path, [this, path](int code, const QByteArray &out, const QByteArray &) {
        if (Project *p = byPath(path)) {
            const QString remote = code == 0 ? QString::fromUtf8(out).trimmed() : QString();
            if (remote != p->git.remote) {
                p->git.remote = remote;
                emit projectsChanged();
                // The first time a project's GitHub remote is known its CI can
                // be asked for.
                if (m_ciEnabled && p->ci.state == "off")
                    refreshCi();
            }
        }
    });
}

void Workspace::refreshCi() {
    if (!m_ciEnabled)
        return;
    const QString gh = findTool("gh");
    for (auto &p : m_projects) {
        if (Projects::githubSlug(p.git.remote).isEmpty()) {
            if (!p.git.remote.isEmpty() || p.git.known) {
                p.ci = CiState();
                p.ci.state = "none";
            }
            continue;
        }
        if (gh.isEmpty()) {
            p.ci = CiState();
            p.ci.state = "error";
            p.ci.message = tr("The GitHub CLI (gh) is not installed");
            continue;
        }
        const QString path = p.path;
        run(gh, Projects::runArguments(), path, [this, path](int code, const QByteArray &out, const QByteArray &err) {
            Project *p = byPath(path);
            if (!p || !m_ciEnabled)
                return;
            if (code == 0) {
                p->ci = Projects::parseRuns(out);
            } else {
                p->ci = CiState();
                p->ci.state = "error";
                p->ci.message = QString::fromUtf8(err).trimmed().section('\n', 0, 0);
                if (p->ci.message.isEmpty())
                    p->ci.message = tr("gh could not read the CI runs");
            }
            emit projectsChanged();
        });
    }
    emit projectsChanged();
}

void Workspace::run(const QString &program, const QStringList &arguments, const QString &directory,
                    const std::function<void(int, const QByteArray &, const QByteArray &)> &done) {
    auto *process = new QProcess(this);
    process->setWorkingDirectory(directory);
    // gh asks before it pages or prompts only on a terminal, but say so
    // anyway so it never waits for input nobody can give.
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("GH_PROMPT_DISABLED", "1");
    environment.insert("GIT_OPTIONAL_LOCKS", "0");
    process->setProcessEnvironment(environment);
    ++m_running;
    auto finished = std::make_shared<bool>(false);
    auto finish = [this, process, done, finished](int code) {
        if (*finished)
            return;
        *finished = true;
        --m_running;
        done(code, process->readAllStandardOutput(), process->readAllStandardError());
        process->deleteLater();
    };
    connect(process, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus status) {
        finish(status == QProcess::NormalExit ? code : 1);
    });
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            finish(-1);
    });
    QTimer::singleShot(30000, process, [process] { process->kill(); });
    process->start(program, arguments);
}

bool Workspace::waitForIdle(int milliseconds) {
    QElapsedTimer timer;
    timer.start();
    while (m_running > 0 && timer.elapsed() < milliseconds)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    return m_running == 0;
}

bool Workspace::edit(const std::function<QString(const QString &)> &change) {
    Project *p = currentProject();
    if (!p)
        return false;
    QString before;
    if (p->hasTodo && !Todo::read(p->todoPath(), &before)) {
        setMessage(tr("Could not read %1").arg(p->todoPath()));
        return false;
    }
    const QString after = change(before);
    if (after.isNull() || after == before)
        return false;
    QString error;
    if (!Todo::write(p->todoPath(), after, &error)) {
        setMessage(tr("Could not save %1: %2").arg(p->todoPath(), error));
        return false;
    }
    m_undo << Step{p->todoPath(), p->hasTodo ? before : QString(), after};
    m_redo.clear();
    emit historyChanged();
    reloadTodos();
    return true;
}

bool Workspace::toggle(int number) {
    return edit([number](const QString &text) { return Todo::toggle(text, number); });
}

bool Workspace::add(const QString &text, const QString &section) {
    Project *p = currentProject();
    if (!p)
        return false;
    return edit([&](const QString &current) {
        return Todo::add(current.isEmpty() ? Todo::starter() : current, text, section);
    });
}

bool Workspace::rename(int number, const QString &text) {
    return edit([&](const QString &current) { return Todo::rename(current, number, text); });
}

bool Workspace::remove(int number) {
    return edit([number](const QString &text) { return Todo::remove(text, number); });
}

bool Workspace::createTodo() {
    Project *p = currentProject();
    if (!p || p->hasTodo)
        return false;
    return edit([](const QString &) { return Todo::starter(); });
}

bool Workspace::undo() { return replay(m_undo, m_redo, false); }
bool Workspace::redo() { return replay(m_redo, m_undo, true); }

bool Workspace::replay(QList<Step> &from, QList<Step> &to, bool forward) {
    if (from.isEmpty())
        return false;
    const Step step = from.last();
    const QString expected = forward ? step.before : step.after;
    const QString wanted = forward ? step.after : step.before;
    QString current;
    const bool exists = Todo::read(step.path, &current);
    // Someone else (an editor, an agent) changed the file since; going back
    // would throw their change away, so stop and say why.
    if ((exists ? current : QString()) != expected) {
        setMessage(tr("%1 changed outside rumo, so there is nothing to undo").arg(QDir(m_root).relativeFilePath(step.path)));
        m_undo.clear();
        m_redo.clear();
        emit historyChanged();
        return false;
    }
    QString error;
    const bool ok = wanted.isNull() ? QFile::remove(step.path) : Todo::write(step.path, wanted, &error);
    if (!ok) {
        setMessage(tr("Could not save %1: %2").arg(step.path, error));
        return false;
    }
    from.removeLast();
    to << step;
    emit historyChanged();
    // Undo happens where the change was made, even after moving on.
    for (int i = 0; i < m_projects.size(); ++i)
        if (m_projects[i].todoPath() == step.path)
            setCurrent(i);
    reloadTodos();
    return true;
}

QString Workspace::findTool(const QString &name) const {
    if (name == "gh" && !m_tools.gh.isEmpty())
        return m_tools.gh;
    // Started from the launcher, PATH may not include tools installed with
    // mise or into ~/.local/bin.
    QString found = QStandardPaths::findExecutable(name);
    if (found.isEmpty())
        found = QStandardPaths::findExecutable(name, {QDir::homePath() + "/.local/share/mise/shims",
                                                      QDir::homePath() + "/.local/bin", "/usr/local/bin"});
    return found;
}

bool Workspace::launch(const QStringList &command) {
    QStringList full;
    if (!m_tools.terminal.isEmpty()) {
        full << m_tools.terminal << command;
    } else if (!QStandardPaths::findExecutable("uwsm-app").isEmpty()) {
        full << "uwsm-app" << "--" << "xdg-terminal-exec" << command;
    } else if (!QStandardPaths::findExecutable("xdg-terminal-exec").isEmpty()) {
        full << "xdg-terminal-exec" << command;
    } else {
        setMessage(tr("No terminal found: rumo opens one with xdg-terminal-exec"));
        return false;
    }
    if (!QProcess::startDetached(full.first(), full.mid(1))) {
        setMessage(tr("Could not start %1").arg(full.first()));
        return false;
    }
    return true;
}

void Workspace::openClaude(int number) {
    Project *p = currentProject();
    if (!p)
        return;
    QString prompt;
    const auto &items = p->todo.items;
    if (number >= 1 && number <= items.size())
        prompt = tr("Read TODO.md and work on this item: \"%1\". Mark it done in TODO.md when it is finished, "
                    "and add anything left over as new items.").arg(items[number - 1].text);
    else
        prompt = tr("Read TODO.md, tell me where this project stands, and suggest the next open item to work on.");
    // Through an interactive shell, so the user's PATH (mise, ~/.local/bin)
    // finds claude; when it exits, the shell stays open in the project.
    launch({"--dir=" + p->path, "-e", "bash", "-ic", "claude \"$1\"; exec bash -i", "rumo", prompt});
}

void Workspace::openTodo() {
    Project *p = currentProject();
    if (!p)
        return;
    if (!p->hasTodo && !createTodo())
        return;
    const QString editor = QStandardPaths::findExecutable("omarchy-launch-editor");
    if (!editor.isEmpty() && QProcess::startDetached(editor, {p->todoPath()}))
        return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(p->todoPath()));
}

void Workspace::openGitHub() {
    Project *p = currentProject();
    if (!p)
        return;
    if (p->githubUrl().isEmpty()) {
        setMessage(tr("%1 has no GitHub remote").arg(p->name));
        return;
    }
    QDesktopServices::openUrl(QUrl(p->githubUrl()));
}

void Workspace::openCi() {
    Project *p = currentProject();
    if (!p)
        return;
    const QString url = !p->ci.url.isEmpty() ? p->ci.url : p->githubUrl().isEmpty() ? QString() : p->githubUrl() + "/actions";
    if (url.isEmpty()) {
        setMessage(tr("%1 has no GitHub remote").arg(p->name));
        return;
    }
    QDesktopServices::openUrl(QUrl(url));
}

void Workspace::openFolder() {
    if (Project *p = currentProject())
        launch({"--dir=" + p->path});
}

void Workspace::setMessage(const QString &message) {
    if (message == m_message)
        return;
    m_message = message;
    emit messageChanged();
}

void Workspace::dismissMessage() { setMessage({}); }
