QT += core gui widgets network

CONFIG += c++17
TEMPLATE = app
TARGET = chatclient

INCLUDEPATH += ../common

SOURCES += \
    main.cpp \
    clientwindow.cpp

HEADERS += \
    clientwindow.h \
    ../common/protocol.h

win32-g++ {
    QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
}
