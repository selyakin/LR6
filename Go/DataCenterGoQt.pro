# Проект для Qt Creator. Компиляцией Qt и Go управляет go build.
TEMPLATE = app
TARGET = DataCenterGoQt
CONFIG -= qt app_bundle
CONFIG += console
DISTFILES += go.mod go.sum main.go database.go tables.go reports.go qt.go \
             main_test.go qt.cpp qt.h theme.h style.qss sql/queries.sql \
             sql/create.sql build.sh README.md

# Go сам проверяет, какие файлы изменились.
PRE_TARGETDEPS += FORCE
QMAKE_LINK = sh $$shell_quote($$PWD/build.sh) $$shell_quote($$OUT_PWD/$$TARGET)
