# Mbed TLS 2.28.10 and Mozilla's root certificates, used where Windows itself has no TLS 1.2.
DEFINES += MBEDTLS_CONFIG_FILE='\'"driverpack_tls_config.h"\''
INCLUDEPATH += $$PWD/mbedtls $$PWD/mbedtls/include $$PWD/mbedtls/library
SOURCES += $$files($$PWD/mbedtls/library/*.c) $$PWD/../src/web_request.cpp
HEADERS += $$PWD/../src/web_request.h $$PWD/mbedtls/driverpack_tls_config.h
RESOURCES += $$PWD/tls_roots.qrc
win32:LIBS += -lwininet -lws2_32 -ladvapi32
QMAKE_CFLAGS += -std=gnu99
