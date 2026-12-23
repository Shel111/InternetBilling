QT += core gui widgets sql
CONFIG += c++17
TEMPLATE = app
TARGET = InternetBilling
msvc:QMAKE_CXXFLAGS += /utf-8

INCLUDEPATH += src/domain src/database src/pricing src/states src/services src/reports src/ui
SOURCES += src/main.cpp
SOURCES += src/database/storage.cpp \
    src/pricing/pricing.cpp \
    src/reports/report.cpp \
    src/services/facade.cpp \
    src/services/services.cpp \
    src/states/state.cpp \
    src/ui/mainwindow.cpp
HEADERS += src/database/storage.h \
    src/domain/domain.h \
    src/pricing/pricing.h \
    src/reports/report.h \
    src/services/facade.h \
    src/services/services.h \
    src/states/state.h \
    src/ui/mainwindow.h
FORMS += src/ui/chargedialog.ui \
    src/ui/mainwindow.ui \
    src/ui/paymentdialog.ui \
    src/ui/subscriberdialog.ui \
    src/ui/tariffdialog.ui

DISTFILES += docs/iteration-1.md \
             docs/use-cases.puml \
             tests/storage_test.cpp \
             tests/window_test.cpp \
             CMakeLists.txt
DISTFILES += docs/iteration-2.md docs/use-cases-2.puml

DISTFILES += docs/iteration-3.md

SOURCES += src/database/demo.cpp
HEADERS += src/database/demo.h

RESOURCES += resources/resources.qrc

SOURCES += src/ui/revenuechart.cpp
HEADERS += src/ui/revenuechart.h
