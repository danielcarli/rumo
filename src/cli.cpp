#include "cli.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <cstdio>

#include "project.h"

namespace {

QString tr(const char *text) { return QCoreApplication::translate("Cli", text); }

void out(const QString &text) {
    std::fputs(text.toUtf8().constData(), stdout);
    std::fflush(stdout);
}

int fail(const QString &text) {
    std::fputs((text + "\n").toUtf8().constData(), stderr);
    return 1;
}

void printJson(const QJsonValue &value) {
    const QJsonDocument document = value.isArray() ? QJsonDocument(value.toArray()) : QJsonDocument(value.toObject());
    out(QString::fromUtf8(document.toJson(QJsonDocument::Indented)));
}

// Pulls "--flag" and "--option value" out of the arguments, leaving the rest.
bool takeFlag(QStringList &arguments, const QString &flag) { return arguments.removeAll(flag) > 0; }

QString takeOption(QStringList &arguments, const QString &option) {
    const int index = arguments.indexOf(option);
    if (index < 0 || index + 1 >= arguments.size())
        return {};
    const QString value = arguments.at(index + 1);
    arguments.remove(index, 2);
    return value;
}

QString rootFrom(QStringList &arguments) {
    const QString root = takeOption(arguments, "--root");
    return root.isEmpty() ? Projects::defaultRoot() : QDir(root).absolutePath();
}

// A project by name under the root, or by path ("." inside a repository).
QString resolve(const QString &root, const QString &name, QString *error) {
    if (name == "." || name.contains('/')) {
        const QString repository = Projects::repositoryOf(name);
        if (repository.isEmpty())
            *error = tr("%1 is not inside a git repository").arg(name);
        return repository;
    }
    const QStringList paths = Projects::scan(root);
    for (const auto &path : paths)
        if (QFileInfo(path).fileName() == name)
            return path;
    for (const auto &path : paths)
        if (QFileInfo(path).fileName().compare(name, Qt::CaseInsensitive) == 0)
            return path;
    QStringList names;
    for (const auto &path : paths)
        names << QFileInfo(path).fileName();
    *error = tr("No project named %1 in %2. Projects: %3").arg(name, root, names.join(", "));
    return {};
}

void loadCi(Project &project) {
    project.ci.state = "none";
    if (Projects::githubSlug(project.git.remote).isEmpty())
        return;
    QString gh = QStandardPaths::findExecutable("gh");
    if (gh.isEmpty())
        gh = QStandardPaths::findExecutable("gh", {QDir::homePath() + "/.local/share/mise/shims"});
    if (gh.isEmpty()) {
        project.ci.state = "error";
        project.ci.message = tr("The GitHub CLI (gh) is not installed");
        return;
    }
    QProcess process;
    process.setWorkingDirectory(project.path);
    process.start(gh, Projects::runArguments());
    if (!process.waitForFinished(20000) || process.exitCode() != 0) {
        project.ci.state = "error";
        project.ci.message = QString::fromUtf8(process.readAllStandardError()).trimmed();
        return;
    }
    project.ci = Projects::parseRuns(process.readAllStandardOutput());
}

QString gitSummary(const GitState &git) {
    QStringList parts;
    if (!git.branch.isEmpty())
        parts << git.branch;
    if (git.ahead)
        parts << QString("↑%1").arg(git.ahead);
    if (git.behind)
        parts << QString("↓%1").arg(git.behind);
    if (git.changes)
        parts << tr("%1 changed").arg(git.changes);
    return parts.join(" ");
}

int list(QStringList arguments) {
    const bool json = takeFlag(arguments, "--json");
    const bool ci = takeFlag(arguments, "--ci");
    const QString root = rootFrom(arguments);
    QJsonArray projects;
    for (const QString &path : Projects::scan(root)) {
        Project project = Projects::load(path);
        Projects::loadGitNow(project);
        if (ci)
            loadCi(project);
        if (json) {
            projects.append(project.toJson(false));
            continue;
        }
        QString line = QString("%1  %2").arg(project.name, -20).arg(
            project.hasTodo ? tr("%1 open, %2 done").arg(project.todo.openCount()).arg(project.todo.doneCount())
                            : tr("no TODO.md"), -22);
        line += "  " + gitSummary(project.git);
        if (ci && project.ci.state != "none")
            line += "  CI: " + project.ci.state;
        out(line + "\n");
    }
    if (json)
        printJson(projects);
    return 0;
}

int show(QStringList arguments) {
    const bool json = takeFlag(arguments, "--json");
    const bool all = takeFlag(arguments, "--all");
    const QString root = rootFrom(arguments);
    if (arguments.size() != 1)
        return Cli::usage(2);
    QString error;
    const QString path = resolve(root, arguments.first(), &error);
    if (path.isEmpty())
        return fail(error);
    Project project = Projects::load(path);
    Projects::loadGitNow(project);
    if (json) {
        printJson(project.toJson(true));
        return 0;
    }
    out(QString("%1  (%2)\n").arg(project.name, gitSummary(project.git)));
    if (!project.hasTodo) {
        out(tr("No TODO.md yet; `rumo add %1 \"...\"` creates one.").arg(project.name) + "\n");
        return 0;
    }
    QString section = "\x01";
    for (const auto &item : project.todo.items) {
        if (item.done && !all)
            continue;
        if (item.section != section) {
            section = item.section;
            if (!section.isEmpty())
                out("\n## " + section + "\n");
        }
        out(QString("%1%2. [%3] %4\n").arg(QString(item.depth * 2, ' ')).arg(item.number, 3)
                .arg(item.done ? "x" : " ", item.text));
    }
    if (!all && project.todo.doneCount())
        out("\n" + tr("%1 done items hidden; --all shows them.").arg(project.todo.doneCount()) + "\n");
    return 0;
}

// done, reopen, remove, and add share loading, writing, and reporting.
int change(const QString &command, QStringList arguments) {
    const bool json = takeFlag(arguments, "--json");
    const QString section = takeOption(arguments, "--section");
    const QString root = rootFrom(arguments);
    if (arguments.size() < 2)
        return Cli::usage(2);
    QString error;
    const QString path = resolve(root, arguments.takeFirst(), &error);
    if (path.isEmpty())
        return fail(error);
    const QString needle = arguments.join(' ');
    Project project = Projects::load(path);
    QString text;
    if (project.hasTodo && !Todo::read(project.todoPath(), &text, &error))
        return fail(tr("Could not read %1: %2").arg(project.todoPath(), error));

    QString changed;
    int number = 0;
    if (command == "add") {
        changed = Todo::add(text.isEmpty() ? Todo::starter() : text, needle, section);
        number = Todo::parse(changed).items.isEmpty() ? 0 : -1;
    } else {
        bool ambiguous = false;
        number = Todo::find(project.todo, needle, &ambiguous);
        if (number == 0)
            return fail(ambiguous ? tr("More than one item matches \"%1\"; use its number (rumo show %2).").arg(needle, project.name)
                                  : tr("No item matches \"%1\" in %2.").arg(needle, project.name));
        changed = command == "done"     ? Todo::setDone(text, number, true)
                : command == "reopen"   ? Todo::setDone(text, number, false)
                                        : Todo::remove(text, number);
    }
    if (changed.isNull())
        return fail(tr("Nothing to change."));
    if (changed != text && !Todo::write(project.todoPath(), changed, &error))
        return fail(tr("Could not save %1: %2").arg(project.todoPath(), error));

    // Report the item as it now stands; a new one is the one that wasn't
    // there before.
    const TodoDocument after = Todo::parse(changed);
    TodoItem item;
    if (command == "add") {
        for (const auto &candidate : after.items)
            if (candidate.text == needle.simplified() && !candidate.done)
                item = candidate;
    } else if (command != "remove") {
        item = after.items.value(number - 1);
    } else {
        item = project.todo.items.value(number - 1);
    }
    if (json) {
        printJson(QJsonObject{
            {"project", project.name},
            {"todo", project.todoPath()},
            {"action", command},
            {"item", QJsonObject{{"number", item.number}, {"text", item.text}, {"done", item.done}, {"section", item.section}}},
            {"open", after.openCount()},
            {"done", after.doneCount()},
        });
    } else {
        const QString verb = command == "add" ? tr("Added") : command == "done" ? tr("Done") : command == "reopen" ? tr("Reopened") : tr("Removed");
        out(QString("%1 %2. %3  (%4)\n").arg(verb).arg(item.number).arg(item.text,
            tr("%1 open in %2").arg(after.openCount()).arg(project.name)));
    }
    return 0;
}

int init(QStringList arguments) {
    const bool json = takeFlag(arguments, "--json");
    const QString root = rootFrom(arguments);
    QStringList paths;
    if (arguments.isEmpty()) {
        paths = Projects::scan(root);
    } else {
        for (const auto &name : arguments) {
            QString error;
            const QString path = resolve(root, name, &error);
            if (path.isEmpty())
                return fail(error);
            paths << path;
        }
    }
    QJsonArray created;
    for (const auto &path : paths) {
        const QString todo = path + "/TODO.md";
        if (QFileInfo::exists(todo))
            continue;
        QString error;
        if (!Todo::write(todo, Todo::starter(), &error))
            return fail(tr("Could not save %1: %2").arg(todo, error));
        created.append(todo);
        if (!json)
            out(tr("Created %1").arg(todo) + "\n");
    }
    if (json)
        printJson(created);
    else if (created.isEmpty())
        out(tr("Every project already has a TODO.md.") + "\n");
    return 0;
}

// One JSON line whenever the open count changes, for the bar widget. It
// watches the root (new projects), each project directory (TODO.md being
// replaced), and each TODO.md (written in place).
int watch(QStringList arguments) {
    const QString root = rootFrom(arguments);
    QFileSystemWatcher watcher;
    QTimer debounce, poll;
    QString last;

    auto emitState = [&] {
        const auto watched = watcher.files() + watcher.directories();
        if (!watched.isEmpty())
            watcher.removePaths(watched);
        if (QFileInfo::exists(root))
            watcher.addPath(root);
        int total = 0;
        QJsonArray projects;
        for (const auto &path : Projects::scan(root)) {
            const Project project = Projects::load(path);
            watcher.addPath(path);
            if (project.hasTodo)
                watcher.addPath(project.todoPath());
            total += project.todo.openCount();
            projects.append(QJsonObject{{"name", project.name}, {"open", project.todo.openCount()},
                                        {"todo", project.hasTodo}});
        }
        const QString line = QString::fromUtf8(QJsonDocument(QJsonObject{{"open", total}, {"projects", projects}})
                                                   .toJson(QJsonDocument::Compact));
        if (line != last) {
            last = line;
            out(line + "\n");
        }
    };

    debounce.setSingleShot(true);
    debounce.setInterval(200);
    QObject::connect(&debounce, &QTimer::timeout, emitState);
    QObject::connect(&watcher, &QFileSystemWatcher::fileChanged, &debounce, qOverload<>(&QTimer::start));
    QObject::connect(&watcher, &QFileSystemWatcher::directoryChanged, &debounce, qOverload<>(&QTimer::start));
    // Inotify can miss a directory that is replaced wholesale; a slow poll
    // catches whatever the watch did not.
    poll.setInterval(60000);
    QObject::connect(&poll, &QTimer::timeout, emitState);
    poll.start();
    emitState();
    return QCoreApplication::exec();
}

bool writeFile(const QString &path, const QByteArray &data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

int skill(QStringList arguments) {
    if (arguments.value(0) != "install")
        return Cli::usage(2);
    QFile source(":/skill/SKILL.md");
    if (!source.open(QIODevice::ReadOnly))
        return fail(tr("The skill is missing from this build."));
    const QString target = QDir::homePath() + "/.claude/skills/rumo/SKILL.md";
    if (!writeFile(target, source.readAll()))
        return fail(tr("Could not save %1").arg(target));
    out(tr("Installed the rumo skill for Claude Code in %1").arg(target) + "\n");
    return 0;
}

// `rumo install-bar`: puts the compass in the Omarchy bar, before the power
// button. The package runs it for everyone logged in, and an autostart entry
// at each login, so updates reach every copy. Once placed it is never placed
// again: taken off the bar, it stays off (`--force` puts it back).
int installBar(QStringList arguments) {
    const bool force = takeFlag(arguments, "--force");
    const bool wait = takeFlag(arguments, "--wait");
    const QString home = QDir::homePath();
    if (!QFileInfo::exists(home + "/.config/omarchy")) {
        out(tr("Not an Omarchy desktop; nothing to do.") + "\n");
        return 0;
    }

    // Started by systemd or autostart, PATH may lack Omarchy's commands.
    const QString omarchyBin = qEnvironmentVariable("OMARCHY_PATH", "/usr/share/omarchy") + "/bin";
    if (!qEnvironmentVariable("PATH").split(':').contains(omarchyBin))
        qputenv("PATH", (omarchyBin + ":" + qEnvironmentVariable("PATH")).toLocal8Bit());

    const QString source = qEnvironmentVariable("RUMO_BAR_PLUGIN", "/usr/share/rumo/bar-plugin");
    const QString dest = home + "/.config/omarchy/plugins/rumo";
    QDir src(source);
    QStringList files = src.entryList({"*.json", "*.qml"}, QDir::Files);
    for (const QString &f : QDir(source + "/i18n").entryList({"*.json"}, QDir::Files))
        files << "i18n/" + f;
    if (files.isEmpty())
        return fail(tr("No bar plugin found in %1").arg(source));
    bool changed = false;
    // Copy only what differs: the shell reloads the plugin on every write.
    for (const QString &f : files) {
        QFile in(src.filePath(f)), current(dest + "/" + f);
        if (!in.open(QIODevice::ReadOnly))
            continue;
        const QByteArray data = in.readAll();
        if (current.open(QIODevice::ReadOnly) && current.readAll() == data)
            continue;
        if (writeFile(dest + "/" + f, data))
            changed = true;
    }

    const QString marker = home + "/.local/state/rumo/bar-placed";
    if (QFileInfo::exists(marker) && !force) {
        out((changed ? tr("Updated the rumo bar widget.") : tr("The rumo bar widget is up to date.")) + "\n");
        return 0;
    }
    auto onBar = [&] {
        QFile shell(home + "/.config/omarchy/shell.json");
        return shell.open(QIODevice::ReadOnly) && shell.readAll().contains("\"rumo.bar\"");
    };
    auto exec = [](const QStringList &command) {
        QProcess p;
        p.start(command.first(), command.mid(1));
        return p.waitForFinished(15000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
    };
    // At login the shell may still be starting; give it up to a minute.
    for (int attempt = 0; attempt < (wait ? 30 : 1); ++attempt) {
        if (attempt)
            QThread::sleep(2);
        if (!onBar()) {
            exec({"omarchy-shell", "shell", "rescanPlugins"});
            if (!exec({"omarchy", "plugin", "enable", "rumo.bar", "--before", "omarchy.power"}))
                exec({"omarchy", "plugin", "enable", "rumo.bar", "--section", "right"});
        }
        if (onBar()) {
            writeFile(marker, {});
            out(tr("The rumo compass is in the bar.") + "\n");
            return 0;
        }
    }
    return fail(tr("Could not reach the Omarchy shell; the widget will be placed at next login."));
}

int uninstallBar() {
    QProcess::execute("omarchy", {"plugin", "disable", "rumo.bar"});
    QDir(QDir::homePath() + "/.config/omarchy/plugins/rumo").removeRecursively();
    QFile::remove(QDir::homePath() + "/.local/state/rumo/bar-placed");
    return 0;
}

}

bool Cli::isCommand(const QString &name) {
    static const QSet<QString> commands{"list", "show", "add", "done", "reopen", "remove", "init", "watch",
                                        "skill", "install-bar", "uninstall-bar", "help", "--help", "-h"};
    return commands.contains(name);
}

int Cli::run(const QString &command, QStringList arguments) {
    if (command == "list")
        return list(arguments);
    if (command == "show")
        return show(arguments);
    if (command == "add" || command == "done" || command == "reopen" || command == "remove")
        return change(command, arguments);
    if (command == "init")
        return init(arguments);
    if (command == "watch")
        return watch(arguments);
    if (command == "skill")
        return skill(arguments);
    if (command == "install-bar")
        return installBar(arguments);
    if (command == "uninstall-bar")
        return uninstallBar();
    return usage(0);
}

int Cli::usage(int code) {
    const QString text = tr(
        "rumo — what's left to do in each project, kept in its TODO.md\n"
        "\n"
        "usage: rumo [open]                         open the window\n"
        "       rumo list [--json] [--ci]           every project: open items, git, CI\n"
        "       rumo show <project> [--all] [--json]  a project's checklist, numbered\n"
        "       rumo add <project> <text> [--section <name>]\n"
        "       rumo done <project> <number|text>   mark an item done\n"
        "       rumo reopen <project> <number|text>\n"
        "       rumo remove <project> <number|text>\n"
        "       rumo init [project...]              create TODO.md where it is missing\n"
        "       rumo watch                          a JSON line on every change (bar widget)\n"
        "       rumo skill install                  teach Claude Code to keep TODO.md\n"
        "       rumo install-bar [--force]          put the compass in the Omarchy bar\n"
        "       rumo uninstall-bar\n"
        "\n"
        "<project> is a folder name under the root (~/Work, or $RUMO_ROOT, or --root <dir>),\n"
        "or a path such as \".\" for the repository you are in.\n");
    std::fputs(text.toUtf8().constData(), code == 0 ? stdout : stderr);
    return code;
}
