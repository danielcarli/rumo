QT += core gui qml quick quickcontrols2

CONFIG += c++17 release
TARGET = rumo
TEMPLATE = app

HEADERS += \
    src/cli.h \
    src/project.h \
    src/theme.h \
    src/todo.h \
    src/translator.h \
    src/workspace.h

SOURCES += \
    src/main.cpp \
    src/cli.cpp \
    src/project.cpp \
    src/theme.cpp \
    src/todo.cpp \
    src/translator.cpp \
    src/workspace.cpp

RESOURCES += src/resources.qrc
