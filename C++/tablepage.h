#pragma once

#include <QWidget>
#include <QStringList>
#include <QVariant>
#include <QVector>

class QTableWidget;
class QLineEdit;
class QPushButton;
class QLabel;

enum class Kind { Text, Number, Reference, Status };

// Для связи справочник возвращает две колонки: id и подпись.
struct Field {
    QString name;
    QString label;
    Kind kind = Kind::Text;
    QString lookup = {};
    QStringList options = {};
};

struct Table {
    QString name;
    QString title;
    QVector<Field> fields;
};

class TablePage : public QWidget {
public:
    explicit TablePage(Table description, QWidget *parent = nullptr);
    void reload(int selectId = -1);

private:
    Table table;
    QTableWidget *grid;
    QLineEdit *search;
    QPushButton *editButton;
    QPushButton *deleteButton;
    QLabel *counter;

    void filter();
    void updateActions();
    int currentId() const;
    void edit(bool adding);
    void removeRow();
};
