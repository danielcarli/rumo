#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// A project's TODO.md: Markdown with "## Section" headings and "- [ ] item"
// checklists. Only the checklist lines are ever touched; every other line,
// blank or not, is written back exactly as it was read, so notes, code
// blocks, and links that people or agents put in the file survive edits.
struct TodoItem {
    int number = 0;     // 1-based, in file order: what `rumo done <project> 3` names
    int line = 0;       // 0-based line in the file
    int depth = 0;      // nesting level, two spaces per level
    bool done = false;
    QString text;
    QString section;    // the nearest heading above, without the #s
};

struct TodoDocument {
    QStringList lines;
    QList<TodoItem> items;
    QStringList sections;   // every "##" or deeper heading, in order
    QString title;          // the "# " heading, if any

    int openCount() const;
    int doneCount() const;
};

namespace Todo {

TodoDocument parse(const QString &text);

// Each edit takes the whole file and returns it changed, or a null string
// when the item number does not exist.
QString setDone(const QString &text, int number, bool done);
QString toggle(const QString &text, int number);
QString rename(const QString &text, int number, const QString &newText);
QString remove(const QString &text, int number);
// Appends to the end of the named section's checklist, creating the section
// when it does not exist. An empty section means the first one in the file.
QString add(const QString &text, const QString &item, const QString &section = {});

// Finds an item by number ("3") or, failing that, by a case-insensitive
// fragment of its text, preferring open items. Returns 0 when nothing
// matches or a fragment is ambiguous.
int find(const TodoDocument &document, const QString &needle, bool *ambiguous = nullptr);

QString starter();

bool read(const QString &path, QString *text, QString *error = nullptr);
// Writes beside the target and renames over it, so a crash never leaves a
// half-written TODO.md.
bool write(const QString &path, const QString &text, QString *error = nullptr);

}
