QT += widgets sql
CONFIG += c++17
TEMPLATE = app
TARGET = DataCenter

SOURCES += main.cpp db.cpp window.cpp tablepage.cpp reports.cpp
HEADERS += db.h window.h tablepage.h reports.h theme.h \
           datacenter.h rack.h server.h operatingsystem.h virtualmachine.h
RESOURCES += resources.qrc
DISTFILES += sql/create.sql sql/queries.sql README.md
