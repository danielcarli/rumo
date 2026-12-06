#include "todo.h"

#include <QCoreApplication>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>

namespace {

const QRegularExpression &itemPattern() {
    static const QRegularExpression pattern(R"(^(\s*)[-*+] \[([ xX])\](?:\s+(.*))?$)");
    return pattern;
}

const QRegularExpression &headingPattern() {
    static const QRegularExpression pattern(R"(^(#{1,6})\s+(.*?)\s*#*\s*$)");
    return pattern;
}

int indentOf(const QString &line) {
    int width = 0;
    for (const QChar c : line) {
        if (c == ' ')
            ++width;
        else if (c == '\t')
            width += 4;
        else
            break;
    }
    return width;
}

bool isBlank(const QString &line) { return line.trimmed().isEmpty(); }

// Splits keeping the line ending style; the last empty piece after a final
// newline is dropped and remembered, so joining gives back the same bytes.
QStringList splitLines(const QString &text, bool *trailingNewline) {
    QString normalized = text;
    normalized.replace("\r\n", "\n");
    *trailingNewline = normalized.endsWith('\n');
    QStringList lines = normalized.split('\n');
    if (*trailingNewline)
        lines.removeLast();
    return lines;
}

QString joinLines(const QStringList &lines, bool trailingNewline) {
    return lines.join('\n') + (trailingNewline || lines.isEmpty() ? "\n" : "");
}

// The line after an item's own children and continuation lines.
int endOfItem(const QStringList &lines, int line) {
    const int indent = indentOf(lines[line]);
    int end = line + 1;
    for (int i = line + 1; i < lines.size(); ++i) {
        if (isBlank(lines[i]))
            continue;
        if (indentOf(lines[i]) <= indent)
            break;
        end = i + 1;
    }
    return end;
}

}

int TodoDocument::openCount() const {
    int count = 0;
    for (const auto &item : items)
        count += item.done ? 0 : 1;
    return count;
}

int TodoDocument::doneCount() const { return items.size() - openCount(); }

TodoDocument Todo::parse(const QString &text) {
    TodoDocument document;
    bool trailing = false;
    document.lines = splitLines(text, &trailing);

    bool fenced = false;
    QString section;
    for (int i = 0; i < document.lines.size(); ++i) {
        const QString &line = document.lines[i];
        // Checkboxes inside a code block are examples, not work.
        if (line.trimmed().startsWith("```") || line.trimmed().startsWith("~~~")) {
            fenced = !fenced;
            continue;
        }
        if (fenced)
            continue;

        const auto heading = headingPattern().match(line);
        if (heading.hasMatch()) {
            if (heading.captured(1).size() == 1 && document.title.isEmpty()) {
                document.title = heading.captured(2);
            } else if (heading.captured(1).size() > 1) {
                section = heading.captured(2);
                document.sections << section;
            }
            continue;
        }

        const auto match = itemPattern().match(line);
        if (!match.hasMatch())
            continue;
        TodoItem item;
        item.number = document.items.size() + 1;
        item.line = i;
        item.depth = indentOf(match.captured(1)) / 2;
        item.done = match.captured(2) != " ";
        item.text = match.captured(3).trimmed();
        item.section = section;
        document.items << item;
    }
    return document;
}

QString Todo::setDone(const QString &text, int number, bool done) {
    const auto document = parse(text);
    if (number < 1 || number > document.items.size())
        return {};
    bool trailing = false;
    QStringList lines = splitLines(text, &trailing);
    QString &line = lines[document.items[number - 1].line];
    const int box = line.indexOf('[');
    line[box + 1] = done ? QChar('x') : QChar(' ');
    return joinLines(lines, trailing);
}

QString Todo::toggle(const QString &text, int number) {
    const auto document = parse(text);
    if (number < 1 || number > document.items.size())
        return {};
    return setDone(text, number, !document.items[number - 1].done);
}

QString Todo::rename(const QString &text, int number, const QString &newText) {
    const auto document = parse(text);
    const QString clean = newText.simplified();
    if (number < 1 || number > document.items.size() || clean.isEmpty())
        return {};
    bool trailing = false;
    QStringList lines = splitLines(text, &trailing);
    QString &line = lines[document.items[number - 1].line];
    line = line.left(line.indexOf(']') + 1) + " " + clean;
    return joinLines(lines, trailing);
}

QString Todo::remove(const QString &text, int number) {
    const auto document = parse(text);
    if (number < 1 || number > document.items.size())
        return {};
    bool trailing = false;
    QStringList lines = splitLines(text, &trailing);
    const int start = document.items[number - 1].line;
    const int end = endOfItem(lines, start);
    lines.erase(lines.begin() + start, lines.begin() + end);
    return joinLines(lines, trailing);
}

QString Todo::add(const QString &text, const QString &item, const QString &wanted) {
    const QString clean = item.simplified();
    if (clean.isEmpty())
        return {};
    const QString entry = "- [ ] " + clean;
    const auto document = parse(text);
    bool trailing = true;
    QStringList lines = text.isEmpty() ? QStringList() : splitLines(text, &trailing);
    trailing = true;

    const QString section = wanted.trimmed().isEmpty() ? document.sections.value(0) : wanted.trimmed();

    // Find the heading's line and where its section ends (the next heading
    // of the same or a higher level).
    int heading = -1, level = 0, end = lines.size();
    bool fenced = false;
    for (int i = 0; i < lines.size(); ++i) {
        if (lines[i].trimmed().startsWith("```") || lines[i].trimmed().startsWith("~~~"))
            fenced = !fenced;
        if (fenced)
            continue;
        const auto match = headingPattern().match(lines[i]);
        if (!match.hasMatch())
            continue;
        const int thisLevel = match.captured(1).size();
        if (heading >= 0 && thisLevel <= level) {
            end = i;
            break;
        }
        if (heading < 0 && thisLevel > 1 && match.captured(2).compare(section, Qt::CaseInsensitive) == 0) {
            heading = i;
            level = thisLevel;
        }
    }

    if (heading < 0) {
        // A new section at the end; a file with no sections at all gets its
        // items straight after whatever is there.
        while (!lines.isEmpty() && isBlank(lines.last()))
            lines.removeLast();
        if (!section.isEmpty()) {
            if (!lines.isEmpty())
                lines << "";
            lines << "## " + section;
        }
        if (!lines.isEmpty() && !itemPattern().match(lines.last()).hasMatch())
            lines << "";
        lines << entry;
        return joinLines(lines, trailing);
    }

    // After the section's last top-level item and its children, or, in a
    // section with no checklist yet, after its last line of text.
    int position = -1;
    for (const auto &existing : document.items)
        if (existing.line > heading && existing.line < end && existing.depth == 0)
            position = endOfItem(lines, existing.line);
    if (position >= 0) {
        lines.insert(position, entry);
        return joinLines(lines, trailing);
    }
    position = end;
    while (position > heading + 1 && isBlank(lines[position - 1]))
        --position;
    QStringList insert;
    insert << "" << entry;
    if (position < lines.size())
        insert << "";
    for (int i = insert.size() - 1; i >= 0; --i)
        lines.insert(position, insert[i]);
    // Collapse a doubled blank line where the insert met an existing one.
    const int after = position + insert.size();
    if (after < lines.size() && isBlank(lines[after]) && isBlank(lines[after - 1]))
        lines.removeAt(after);
    return joinLines(lines, trailing);
}

int Todo::find(const TodoDocument &document, const QString &needle, bool *ambiguous) {
    if (ambiguous)
        *ambiguous = false;
    bool isNumber = false;
    const int number = needle.trimmed().toInt(&isNumber);
    if (isNumber)
        return number >= 1 && number <= document.items.size() ? number : 0;

    const QString fragment = needle.simplified();
    if (fragment.isEmpty())
        return 0;
    for (const bool open : {true, false}) {
        QList<int> hits;
        for (const auto &item : document.items)
            if (item.done != open && item.text.contains(fragment, Qt::CaseInsensitive))
                hits << item.number;
        // An exact match wins over others that merely contain it.
        for (int hit : hits)
            if (document.items[hit - 1].text.compare(fragment, Qt::CaseInsensitive) == 0)
                return hit;
        if (hits.size() == 1)
            return hits.first();
        if (hits.size() > 1) {
            if (ambiguous)
                *ambiguous = true;
            return 0;
        }
    }
    return 0;
}

QString Todo::starter() {
    return "# " + QCoreApplication::translate("Todo", "To do") + "\n\n## "
         + QCoreApplication::translate("Todo", "Next steps") + "\n";
}

bool Todo::read(const QString &path, QString *text, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    *text = QString::fromUtf8(file.readAll());
    return true;
}

bool Todo::write(const QString &path, const QString &text, QString *error) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0 || !file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}
