QT = core gui
CONFIG += console c++11
CONFIG -= app_bundle
TARGET = DriverPackThemeTests
DEFINES += QT_NO_CAST_FROM_ASCII
SOURCES += theme_tests.cpp ../src/theme_pack.cpp
HEADERS += ../src/theme.h
QMAKE_LFLAGS += -static -static-libgcc -static-libstdc++
