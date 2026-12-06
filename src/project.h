#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include "todo.h"

struct GitState {
    bool known = false;     // false until git has answered at least once
    QString error;
    QString branch;
    bool upstream = false;
    int ahead = 0;
    int behind = 0;
    int changes = 0;        // modified, staged, and untracked paths
    QString remote;         // origin's URL
    QString lastSubject;
    qint64 lastTime = 0;    // seconds since the epoch
};

struct CiState {
    // off: tracking is switched off. none: no runs or not on GitHub.
    // running, success, failure: the latest run. error: gh failed.
    QString state = "off";
    QString workflow;
    QString title;
    QString branch;
    QString url;
    QString message;
};

struct Project {
    QString name;
    QString path;
    bool hasTodo = false;
    TodoDocument todo;
    GitState git;
    CiState ci;

    QString todoPath() const { return path + "/TODO.md"; }
    QString githubUrl() const;
    QJsonObject toJson(bool withItems) const;
};

namespace Projects {

QString defaultRoot();
// Every git repository directly inside root, by name.
QStringList scan(const QString &root);
// The git repository holding path, for "rumo show ." from inside a project.
QString repositoryOf(const QString &path);

Project load(const QString &path);
bool reloadTodo(Project &project);

// Parsers for `git status --porcelain=v2 --branch` and
// `gh run list --json ...`, kept apart from the processes so tests can feed
// them recorded output.
void parseStatus(const QByteArray &output, GitState &state);
void parseLastCommit(const QByteArray &output, GitState &state);
CiState parseRuns(const QByteArray &output);
QString githubSlug(const QString &remote);

QStringList statusArguments();
QStringList lastCommitArguments();
QStringList remoteArguments();
QStringList runArguments();

// Fills in git state by running git and waiting, for the command line.
void loadGitNow(Project &project, const QString &git = "git");

}
