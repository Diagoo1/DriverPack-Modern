QT = core
CONFIG += console c++11
CONFIG -= app_bundle
TEMPLATE = app
TARGET = DriverPackSecureConnectionTests
DEFINES += QT_NO_CAST_FROM_ASCII DRIVERPACK_TLS_TESTS
SOURCES += secure_connection_tests.cpp
include(../native/tls.pri)
QMAKE_LFLAGS += -static -static-libgcc -static-libstdc++
