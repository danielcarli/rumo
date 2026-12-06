#include <QDir>
#include <QFile>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "project.h"
#include "theme.h"
#include "todo.h"
#include "translator.h"
#include "workspace.h"

static const char *sample =
    "# Por fazer\n"
    "\n"
    "## Publicar\n"
    "\n"
    "Notas que não são itens.\n"
    "\n"
    "- [ ] Criar a conta\n"
    "  - [ ] Confirmar o e-mail\n"
    "- [x] Gerar a chave\n"
    "\n"
    "      Host aur\n"
    "        User aur\n"
    "\n"
    "```\n"
    "- [ ] exemplo dentro de código\n"
    "```\n"
    "\n"
    "## Depois\n"
    "\n"
    "Só texto aqui.\n";

class RumoTests : public QObject {
    Q_OBJECT

private slots:
    void parsesItemsSectionsAndSkipsCode()
    {
        const auto doc = Todo::parse(sample);
        QCOMPARE(doc.title, QString("Por fazer"));
        QCOMPARE(doc.sections, QStringList({"Publicar", "Depois"}));
        QCOMPARE(doc.items.size(), 3);
        QCOMPARE(doc.items[1].text, QString("Confirmar o e-mail"));
        QCOMPARE(doc.items[1].depth, 1);
        QVERIFY(doc.items[2].done);
        QCOMPARE(doc.openCount(), 2);
    }

    void toggleTouchesOnlyTheBox()
    {
        const QString after = Todo::toggle(sample, 1);
        QCOMPARE(after, QString(sample).replace("- [ ] Criar a conta", "- [x] Criar a conta"));
        QCOMPARE(Todo::toggle(after, 1), QString(sample));
        QVERIFY(Todo::toggle(sample, 9).isNull());
    }

    void addGoesAfterTheSectionsLastItemAndItsChildren()
    {
        const QString after = Todo::add(sample, "Publicar de verdade", "Publicar");
        const auto doc = Todo::parse(after);
        QCOMPARE(doc.items.size(), 4);
        QCOMPARE(doc.items[3].text, QString("Publicar de verdade"));
        QCOMPARE(doc.items[3].section, QString("Publicar"));
        // After the indented notes that belong to "Gerar a chave".
        QVERIFY(after.indexOf("Publicar de verdade") > after.indexOf("User aur"));
        QVERIFY(after.indexOf("Publicar de verdade") < after.indexOf("```"));
    }

    void addToASectionWithoutItemsAndToANewSection()
    {
        QString after = Todo::add(sample, "Primeiro depois", "depois");
        QVERIFY(after.endsWith("Só texto aqui.\n\n- [ ] Primeiro depois\n"));
        after = Todo::add(after, "Coisa nova", "Ideias");
        QVERIFY(after.endsWith("- [ ] Primeiro depois\n\n## Ideias\n\n- [ ] Coisa nova\n"));
        QCOMPARE(Todo::add("", "Solto"), QString("- [ ] Solto\n"));
    }

    void removeTakesChildrenAndKeepsTheRest()
    {
        const QString after = Todo::remove(sample, 1);
        QVERIFY(!after.contains("Criar a conta"));
        QVERIFY(!after.contains("Confirmar o e-mail"));
        QVERIFY(after.contains("- [x] Gerar a chave"));
        QVERIFY(after.contains("Notas que não são itens."));
    }

    void renameKeepsIndentAndState()
    {
        const QString after = Todo::rename(sample, 2, "  Confirmar  o e-mail hoje ");
        QVERIFY(after.contains("\n  - [ ] Confirmar o e-mail hoje\n"));
    }

    void findsByNumberOrFragment()
    {
        const auto doc = Todo::parse(sample);
        bool ambiguous = false;
        QCOMPARE(Todo::find(doc, "2"), 2);
        QCOMPARE(Todo::find(doc, "chave"), 3);
        QCOMPARE(Todo::find(doc, "CONTA"), 1);
        QCOMPARE(Todo::find(doc, "a", &ambiguous), 0);
        QVERIFY(ambiguous);
        QCOMPARE(Todo::find(doc, "inexistente"), 0);
    }

    void writesAtomically()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("TODO.md");
        QVERIFY(Todo::write(path, sample));
        QString back;
        QVERIFY(Todo::read(path, &back));
        QCOMPARE(back, QString(sample));
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files), QStringList({"TODO.md"}));
    }

    void parsesGitStatus()
    {
        GitState git;
        Projects::parseStatus("# branch.oid abc\n# branch.head main\n# branch.upstream origin/main\n"
                              "# branch.ab +2 -1\n1 .M N... 100644 100644 100644 a b src/x.cpp\n? new.txt\n", git);
        QCOMPARE(git.branch, QString("main"));
        QVERIFY(git.upstream);
        QCOMPARE(git.ahead, 2);
        QCOMPARE(git.behind, 1);
        QCOMPARE(git.changes, 2);
        Projects::parseLastCommit("1765000000\x1f" "Fix the thing\n", git);
        QCOMPARE(git.lastTime, 1765000000);
        QCOMPARE(git.lastSubject, QString("Fix the thing"));
    }

    void parsesCiRuns()
    {
        QCOMPARE(Projects::parseRuns("[]").state, QString("none"));
        auto ci = Projects::parseRuns(R"([{"status":"in_progress","conclusion":"","workflowName":"build","url":"u"}])");
        QCOMPARE(ci.state, QString("running"));
        QCOMPARE(ci.workflow, QString("build"));
        QCOMPARE(Projects::parseRuns(R"([{"status":"completed","conclusion":"success"}])").state, QString("success"));
        QCOMPARE(Projects::parseRuns(R"([{"status":"completed","conclusion":"failure"}])").state, QString("failure"));
        QCOMPARE(Projects::parseRuns("not json").state, QString("error"));
        QCOMPARE(Projects::githubSlug("https://github.com/someone/thing.git"), QString("someone/thing"));
        QCOMPARE(Projects::githubSlug("git@github.com:someone/thing.git"), QString("someone/thing"));
        QCOMPARE(Projects::githubSlug("https://gitlab.com/someone/thing"), QString());
    }

    void workspaceEditsUndoesAndRefusesStaleUndo()
    {
        QTemporaryDir dir;
        if (QProcess::execute("git", {"init", "-q", dir.filePath("one")}) != 0)
            QSKIP("git is not available");
        WorkspaceTools tools;
        tools.gh = "/nonexistent/gh";
        Workspace workspace(dir.path(), dir.filePath("rumo.conf"), tools);
        workspace.setCiEnabled(false);
        QCOMPARE(workspace.projects().size(), 1);
        QCOMPARE(workspace.current(), 0);
        QVERIFY(workspace.add("Primeiro"));
        QCOMPARE(workspace.totalOpen(), 1);
        QVERIFY(workspace.toggle(1));
        QCOMPARE(workspace.totalOpen(), 0);
        QVERIFY(workspace.undo());
        QCOMPARE(workspace.totalOpen(), 1);
        QVERIFY(workspace.redo());
        QCOMPARE(workspace.totalOpen(), 0);

        // An outside edit makes undo stop rather than overwrite it.
        const QString path = dir.filePath("one/TODO.md");
        QString text;
        QVERIFY(Todo::read(path, &text));
        QVERIFY(Todo::write(path, text + "- [ ] De fora\n"));
        QVERIFY(!workspace.undo());
        QVERIFY(!workspace.message().isEmpty());
        QVERIFY(Todo::read(path, &text));
        QVERIFY(text.contains("De fora"));
        QVERIFY(workspace.waitForIdle());
    }

    void workspaceRemembersTheCiSwitch()
    {
        QTemporaryDir dir;
        {
            Workspace workspace(dir.path(), dir.filePath("rumo.conf"));
            QVERIFY(workspace.ciEnabled());
            workspace.setCiEnabled(false);
        }
        Workspace again(dir.path(), dir.filePath("rumo.conf"));
        QVERIFY(!again.ciEnabled());
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        QFile colors(dir.path() + "/theme/colors.toml");
        QVERIFY(colors.open(QIODevice::WriteOnly));
        colors.write("accent = \"#112233\"\n");
        colors.close();

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        auto write = [](const QString &path, const QByteArray &data) {
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
        };
        QVERIFY(write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n"));
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        QVERIFY(write(response, "{\"int\":0}"));

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        QVERIFY(write(response, "{\"int\":6}"));
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorPicksPluralForms()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "ru\n");
        write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"}})");
        write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        QCOMPARE(Translator::pluralCategory("ar", 11), QString("many"));
        QCOMPARE(Translator::pluralCategory("ja", 1), QString("other"));
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(RumoTests)
#include "rumo_tests.moc"
