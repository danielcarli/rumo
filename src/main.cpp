// rumo — what's left to do in each project, kept in its own TODO.md, with
// git and CI beside it, a compass in the bar, and commands agents can drive.

#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

#include "cli.h"
#include "project.h"
#include "theme.h"
#include "translator.h"
#include "workspace.h"

int main(int argc, char *argv[]) {
    QStringList arguments;
    for (int i = 1; i < argc; ++i)
        arguments << QString::fromLocal8Bit(argv[i]);
    const QString command = arguments.value(0);
    const bool cli = Cli::isCommand(command);

    // Commands run without a display, so agents and the bar can call them
    // from anywhere; the window lives behind `rumo` or `rumo open`.
    if (cli)
        qputenv("QT_QPA_PLATFORM", "offscreen");
    else if (!command.isEmpty() && command != "open")
        return Cli::usage(2);

    QGuiApplication app(argc, argv);
    app.setApplicationName("rumo");
    app.setApplicationVersion("0.1.0");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    if (cli)
        return Cli::run(command, arguments.mid(1));

    // Matches the window to rumo.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon.
    app.setDesktopFileName("rumo");
    app.setWindowIcon(QIcon::fromTheme("rumo"));
    QQuickStyle::setStyle("Material");
    for (const char *font : {":/fonts/SpaceGrotesk.ttf", ":/fonts/BarlowCondensed-Medium.ttf",
                             ":/fonts/BarlowCondensed-SemiBold.ttf", ":/fonts/IBMPlexMono-Regular.ttf"})
        QFontDatabase::addApplicationFont(font);

    Theme theme;
    Workspace workspace(Projects::defaultRoot());

    // `rumo open pulso` starts on that project.
    const QString wanted = arguments.value(1);
    if (!wanted.isEmpty()) {
        const QVariantList projects = workspace.projects();
        for (int i = 0; i < projects.size(); ++i)
            if (projects[i].toMap().value("name").toString().compare(wanted, Qt::CaseInsensitive) == 0)
                workspace.setCurrent(i);
    }

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("workspace", &workspace);
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
