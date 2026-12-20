#pragma once
#include <QWidget>

class QComboBox;
class QPlainTextEdit;
class QTableView;
class QSqlQueryModel;
class QLabel;

class Reports : public QWidget {
public:
    explicit Reports(QWidget *parent = nullptr);
    void clearResult();

private:
    QComboBox *selector;
    QPlainTextEdit *sqlText;
    QTableView *result;
    QSqlQueryModel *model;
    QLabel *counter;
    void execute();
};
