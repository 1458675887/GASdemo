QT += widgets
CONFIG += c++17
TARGET = SkillEditor
TEMPLATE = app
msvc: QMAKE_CXXFLAGS += /utf-8
SOURCES += main.cpp SkillTable.cpp
HEADERS += SkillTable.h
DISTFILES += Dash.csv
