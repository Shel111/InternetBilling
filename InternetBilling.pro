QT += core gui widgets sql
CONFIG += c++17
TEMPLATE = app
TARGET = InternetBilling
msvc:QMAKE_CXXFLAGS += /utf-8

INCLUDEPATH += src
SOURCES += src/pricing.cpp src/services.cpp src/report.cpp src/facade.cpp
HEADERS += src/domain.h src/pricing.h src/services.h src/report.h src/facade.h
SOURCES += src/main.cpp \
           src/mainwindow.cpp \
           src/storage.cpp
HEADERS += src/mainwindow.h \
           src/storage.h
FORMS += src/mainwindow.ui \
         src/subscriberdialog.ui \
         src/tariffdialog.ui \
         src/paymentdialog.ui \
         src/chargedialog.ui

DISTFILES += docs/iteration-1.md \
             docs/use-cases.puml \
             tests/storage_test.cpp \
             tests/window_test.cpp \
             CMakeLists.txt
DISTFILES += docs/iteration-2.md docs/use-cases-2.puml

DISTFILES += docs/iteration-3.md
