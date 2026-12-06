#include "project.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>

QString Projects::defaultRoot() {
    const QString fromEnvironment = qEnvironmentVariable("RUMO_ROOT");
    return fromEnvironment.isEmpty() ? QDir::homePath() + "/Work" : QDir(fromEnvironment).absolutePath();
}

QStringList Projects::scan(const QString &root) {
    QStringList paths;
    QDir directory(root);
    const auto entries = directory.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const auto &entry : entries)
        if (QFileInfo::exists(entry.absoluteFilePath() + "/.git"))
            paths << entry.absoluteFilePath();
    return paths;
}

QString Projects::repositoryOf(const QString &path) {
    QString current = QFileInfo(path).absoluteFilePath();
    while (!current.isEmpty()) {
        if (QFileInfo::exists(current + "/.git"))
            return current;
        const QString parent = QFileInfo(current).absolutePath();
        if (parent == current)
            break;
        current = parent;
    }
    return {};
}

Project Projects::load(const QString &path) {
    Project project;
    project.path = QFileInfo(path).absoluteFilePath();
    project.name = QFileInfo(project.path).fileName();
    reloadTodo(project);
    return project;
}

bool Projects::reloadTodo(Project &project) {
    QString text;
    const bool had = project.hasTodo;
    const QStringList before = project.todo.lines;
    project.hasTodo = Todo::read(project.todoPath(), &text);
    project.todo = project.hasTodo ? Todo::parse(text) : TodoDocument();
    return had != project.hasTodo || before != project.todo.lines;
}

void Projects::parseStatus(const QByteArray &output, GitState &state) {
    state.known = true;
    state.error.clear();
    state.upstream = false;
    state.ahead = state.behind = state.changes = 0;
    for (const QByteArray &raw : output.split('\n')) {
        const QString line = QString::fromUtf8(raw);
        if (line.startsWith("# branch.head ")) {
            state.branch = line.mid(14);
        } else if (line.startsWith("# branch.upstream ")) {
            state.upstream = true;
        } else if (line.startsWith("# branch.ab ")) {
            const QStringList parts = line.mid(12).split(' ');
            state.ahead = parts.value(0).mid(1).toInt();
            state.behind = parts.value(1).mid(1).toInt();
        } else if (!line.isEmpty() && !line.startsWith('#')) {
            ++state.changes;
        }
    }
}

void Projects::parseLastCommit(const QByteArray &output, GitState &state) {
    const QList<QByteArray> parts = output.trimmed().split('\x1f');
    state.lastTime = parts.value(0).toLongLong();
    state.lastSubject = QString::fromUtf8(parts.value(1));
}

CiState Projects::parseRuns(const QByteArray &output) {
    CiState ci;
    QJsonParseError error;
    const auto runs = QJsonDocument::fromJson(output, &error).array();
    if (error.error != QJsonParseError::NoError) {
        ci.state = "error";
        ci.message = QString::fromUtf8(output).trimmed().section('\n', 0, 0);
        return ci;
    }
    if (runs.isEmpty()) {
        ci.state = "none";
        return ci;
    }
    const QJsonObject run = runs.first().toObject();
    ci.workflow = run.value("workflowName").toString();
    ci.title = run.value("displayTitle").toString();
    ci.branch = run.value("headBranch").toString();
    ci.url = run.value("url").toString();
    const QString status = run.value("status").toString();
    const QString conclusion = run.value("conclusion").toString();
    if (status != "completed")
        ci.state = "running";
    else if (conclusion == "success" || conclusion == "skipped" || conclusion == "neutral")
        ci.state = "success";
    else if (conclusion == "cancelled")
        ci.state = "cancelled";
    else
        ci.state = "failure";
    return ci;
}

QString Projects::githubSlug(const QString &remote) {
    static const QRegularExpression pattern(R"(github\.com[:/]+([^/\s]+)/([^/\s]+?)(?:\.git)?/?$)");
    const auto match = pattern.match(remote.trimmed());
    return match.hasMatch() ? match.captured(1) + "/" + match.captured(2) : QString();
}

QString Project::githubUrl() const {
    const QString slug = Projects::githubSlug(git.remote);
    return slug.isEmpty() ? QString() : "https://github.com/" + slug;
}

QStringList Projects::statusArguments() { return {"status", "--porcelain=v2", "--branch"}; }
QStringList Projects::lastCommitArguments() { return {"log", "-1", "--format=%ct%x1f%s"}; }
QStringList Projects::remoteArguments() { return {"config", "--get", "remote.origin.url"}; }
QStringList Projects::runArguments() {
    return {"run", "list", "--limit", "1", "--json", "status,conclusion,workflowName,displayTitle,headBranch,url"};
}

void Projects::loadGitNow(Project &project, const QString &git) {
    auto run = [&](const QStringList &arguments, QByteArray *out) {
        QProcess process;
        process.setWorkingDirectory(project.path);
        process.start(git, arguments);
        if (!process.waitForFinished(10000) || process.exitStatus() != QProcess::NormalExit) {
            process.kill();
            return false;
        }
        *out = process.readAllStandardOutput();
        if (process.exitCode() != 0)
            project.git.error = QString::fromUtf8(process.readAllStandardError()).trimmed();
        return process.exitCode() == 0;
    };
    QByteArray out;
    if (run(statusArguments(), &out))
        parseStatus(out, project.git);
    if (run(lastCommitArguments(), &out))
        parseLastCommit(out, project.git);
    if (run(remoteArguments(), &out))
        project.git.remote = QString::fromUtf8(out).trimmed();
}

QJsonObject Project::toJson(bool withItems) const {
    QJsonObject object{
        {"name", name},
        {"path", path},
        {"todo", hasTodo ? todoPath() : QJsonValue()},
        {"open", todo.openCount()},
        {"done", todo.doneCount()},
    };
    if (git.known) {
        object["git"] = QJsonObject{
            {"branch", git.branch},
            {"ahead", git.ahead},
            {"behind", git.behind},
            {"changes", git.changes},
            {"upstream", git.upstream},
            {"remote", git.remote},
            {"lastCommit", git.lastSubject},
            {"lastCommitTime", git.lastTime},
        };
    }
    if (ci.state != "off") {
        object["ci"] = QJsonObject{
            {"state", ci.state},
            {"workflow", ci.workflow},
            {"title", ci.title},
            {"branch", ci.branch},
            {"url", ci.url},
            {"message", ci.message},
        };
    }
    if (withItems) {
        QJsonArray items;
        for (const auto &item : todo.items)
            items.append(QJsonObject{
                {"number", item.number},
                {"text", item.text},
                {"done", item.done},
                {"section", item.section},
                {"depth", item.depth},
            });
        object["items"] = items;
    }
    return object;
}
