#pragma once
#include <QString>
#include <QSqlDatabase>

class QSqlError;

bool login(QSqlDatabase &db);
QString errorText(const QSqlError &error);
