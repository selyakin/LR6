#include "db.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QSqlError>
#include <QSqlQuery>
#include <QVBoxLayout>

QString errorText(const QSqlError &error)
{
    const QString code = error.nativeErrorCode();
    QString hint;
    if (code == "23503")
        hint = "Проверь связи. Нельзя удалить запись, на которую ссылаются другие строки.";
    else if (code == "23505")
        hint = "Такая запись уже существует. Проверь уникальные поля.";
    else if (code == "23514" || code == "22P02")
        hint = "Проверь значения полей и формат IP-адреса.";
    else if (code == "22001")
        hint = "Значение слишком длинное для этого столбца.";
    else if (code == "42P01")
        hint = "Проверь имя базы и наличие пяти таблиц в схеме public.";
    return hint.isEmpty() ? error.text() : hint + "\n\n" + error.text();
}

bool login(QSqlDatabase &db)
{
    QDialog dialog;
    dialog.setWindowTitle("Подключение к PostgreSQL");
    dialog.setMinimumWidth(390);
    auto layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(22, 20, 22, 18);
    layout->setSpacing(15);
    auto title = new QLabel("Учёт оборудования ЦОД");
    title->setObjectName("title");
    layout->addWidget(title);
    auto form = new QFormLayout;
    form->setVerticalSpacing(9);
    auto host = new QLineEdit("127.0.0.1");
    auto port = new QSpinBox;
    port->setButtonSymbols(QAbstractSpinBox::NoButtons);
    port->setRange(1, 65535);
    port->setValue(5432);
    auto base = new QLineEdit("dc_inventory");
    auto user = new QLineEdit("dc_user");
    auto password = new QLineEdit;
    password->setEchoMode(QLineEdit::Password);
    password->setObjectName("password");
    form->addRow("Сервер", host);
    form->addRow("Порт", port);
    form->addRow("База данных", base);
    form->addRow("Пользователь", user);
    form->addRow("Пароль", password);
    layout->addLayout(form);

    auto buttons = new QDialogButtonBox;
    auto submit = buttons->addButton("Подключиться", QDialogButtonBox::AcceptRole);
    submit->setObjectName("primary");
    submit->setDefault(true);
    buttons->addButton("Выход", QDialogButtonBox::RejectRole);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        db.setHostName(host->text().trimmed());
        db.setPort(port->value());
        db.setDatabaseName(base->text().trimmed());
        db.setConnectOptions("connect_timeout=5");
        if (!db.open(user->text().trimmed(), password->text())) {
            QMessageBox::warning(&dialog, "Ошибка подключения", errorText(db.lastError()));
            password->selectAll();
            password->setFocus();
            return;
        }
        QSqlQuery check(db);
        if (!check.exec("SET search_path TO public") ||
            !check.exec("SELECT 1 FROM data_centers, racks, servers, operating_systems, "
                        "virtual_machines LIMIT 0")) {
            const QString error = errorText(check.lastError());
            check.finish();
            db.close();
            QMessageBox::warning(&dialog, "Проверка базы", error);
            return;
        }
        password->clear();
        dialog.accept();
    });
    password->setFocus();
    return dialog.exec() == QDialog::Accepted;
}
