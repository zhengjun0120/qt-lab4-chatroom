QT += core gui widgets network

CONFIG += c++17
TEMPLATE = app
TARGET = chatserver

INCLUDEPATH += ../common

SOURCES += \
    main.cpp \
    serverwindow.cpp \
    chatserver.cpp \
    clientsession.cpp \
    logthread.cpp

HEADERS += \
    serverwindow.h \
    chatserver.h \
    clientsession.h \
    logthread.h \
    ../common/protocol.h

win32-g++ {
    QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
}
