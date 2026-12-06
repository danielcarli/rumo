QT += core gui qml quick testlib
CONFIG += c++17 testcase
TARGET = rumo_tests
TEMPLATE = app

INCLUDEPATH += ../src

HEADERS += ../src/project.h ../src/theme.h ../src/todo.h ../src/translator.h ../src/workspace.h
SOURCES += rumo_tests.cpp ../src/project.cpp ../src/theme.cpp ../src/todo.cpp ../src/translator.cpp ../src/workspace.cpp
