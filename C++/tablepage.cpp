#include "tablepage.h"
#include "db.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <QVBoxLayout>
#include <climits>

static QString statusLabel(const QString &key)
{
    static const QMap<QString, QString> labels = {
        {"online", "В сети"}, {"maintenance", "Обслуживание"}, {"offline", "Не в сети"},
        {"running", "Запущена"}, {"stopped", "Остановлена"}
    };
    return labels.value(key, key);
}

TablePage::TablePage(Table description, QWidget *parent)
    : QWidget(parent), table(description)
{
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 12, 0, 0);
    layout->setSpacing(10);
    auto tools = new QHBoxLayout;
    search = new QLineEdit;
    search->setPlaceholderText("Поиск по таблице");
    search->setClearButtonEnabled(true);
    search->setMaximumWidth(360);
    auto addButton = new QPushButton("Добавить");
    addButton->setObjectName("primary");
    editButton = new QPushButton("Изменить");
    deleteButton = new QPushButton("Удалить");
    deleteButton->setObjectName("danger");
    auto refreshButton = new QPushButton("Обновить");
    tools->addWidget(search);
    tools->addStretch();
    tools->addWidget(addButton);
    tools->addWidget(editButton);
    tools->addWidget(deleteButton);
    tools->addWidget(refreshButton);
    layout->addLayout(tools);

    grid = new QTableWidget;
    QStringList headers{"ID"};
    for (const Field &field : table.fields)
        headers << field.label;
    grid->setColumnCount(headers.size());
    grid->setHorizontalHeaderLabels(headers);
    grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->setSelectionMode(QAbstractItemView::SingleSelection);
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setAlternatingRowColors(true);
    grid->setShowGrid(false);
    grid->verticalHeader()->hide();
    grid->verticalHeader()->setDefaultSectionSize(34);
    grid->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    grid->horizontalHeader()->setStretchLastSection(true);
    grid->horizontalHeader()->setSortIndicator(0, Qt::AscendingOrder);
    grid->setSortingEnabled(true);
    layout->addWidget(grid);
    counter = new QLabel;
    counter->setObjectName("note");
    layout->addWidget(counter);

    connect(search, &QLineEdit::textChanged, this, &TablePage::filter);
    connect(grid, &QTableWidget::itemSelectionChanged, this, &TablePage::updateActions);
    connect(addButton, &QPushButton::clicked, this, [this] { edit(true); });
    connect(editButton, &QPushButton::clicked, this, [this] { edit(false); });
    connect(grid, &QTableWidget::cellDoubleClicked, this, [this] { edit(false); });
    connect(deleteButton, &QPushButton::clicked, this, &TablePage::removeRow);
    connect(refreshButton, &QPushButton::clicked, this, [this] { reload(); });
    updateActions();
}

int TablePage::currentId() const
{
    const auto rows = grid->selectionModel()->selectedRows();
    if (rows.isEmpty() || grid->isRowHidden(rows.first().row()))
        return -1;
    return rows.first().data().toInt();
}

void TablePage::updateActions()
{
    const bool selected = currentId() > 0;
    editButton->setEnabled(selected);
    deleteButton->setEnabled(selected);
}

void TablePage::filter()
{
    const QString text = search->text().trimmed();
    int visible = 0;
    for (int row = 0; row < grid->rowCount(); ++row) {
        bool match = text.isEmpty();
        for (int col = 0; !match && col < grid->columnCount(); ++col) {
            auto item = grid->item(row, col);
            match = item->text().contains(text, Qt::CaseInsensitive);
            if (!match && col && table.fields[col - 1].kind == Kind::Status)
                match = item->data(Qt::UserRole).toString().contains(text, Qt::CaseInsensitive);
        }
        grid->setRowHidden(row, !match);
        if (match)
            ++visible;
    }
    counter->setText(QString("Показано %1 из %2").arg(visible).arg(grid->rowCount()));
    updateActions();
}

void TablePage::reload(int selectId)
{
    grid->setRowCount(0);
    counter->clear();
    QStringList columns{"id"};
    QVector<QMap<int, QString>> captions(table.fields.size());
    for (int i = 0; i < table.fields.size(); ++i) {
        const auto &field = table.fields[i];
        columns << (field.name == "ip_address" ? "host(ip_address)" : field.name);
        if (field.kind != Kind::Reference)
            continue;
        QSqlQuery lookup;
        if (!lookup.exec(field.lookup)) {
            QMessageBox::warning(this, "Загрузка справочника", errorText(lookup.lastError()));
            return;
        }
        while (lookup.next())
            captions[i].insert(lookup.value(0).toInt(), lookup.value(1).toString());
    }

    QSqlQuery q;
    if (!q.exec("SELECT " + columns.join(", ") + " FROM " + table.name + " ORDER BY id")) {
        QMessageBox::warning(this, "Чтение таблицы", errorText(q.lastError()));
        return;
    }
    grid->setSortingEnabled(false);
    while (q.next()) {
        const int row = grid->rowCount();
        grid->insertRow(row);
        for (int col = 0; col < columns.size(); ++col) {
            auto item = new QTableWidgetItem;
            const QVariant raw = q.value(col);
            // Храним ключ отдельно от подписи в таблице.
            item->setData(Qt::UserRole, raw);
            if (col && table.fields[col - 1].kind == Kind::Reference) {
                item->setText(captions[col - 1].value(raw.toInt(), raw.toString()));
            } else if (col && table.fields[col - 1].kind == Kind::Status) {
                const auto key = raw.toString();
                item->setText(statusLabel(key));
                item->setToolTip(key);
                if (key == "online" || key == "running") {
                    QFont font = grid->font();
                    font.setWeight(QFont::DemiBold);
                    item->setFont(font);
                }
            } else {
                item->setData(Qt::DisplayRole, raw);
            }
            grid->setItem(row, col, item);
        }
    }
    grid->setSortingEnabled(true);
    grid->resizeColumnsToContents();
    if (selectId > 0)
        search->clear();
    filter();
    for (int row = 0; selectId > 0 && row < grid->rowCount(); ++row) {
        if (grid->item(row, 0)->text().toInt() == selectId) {
            grid->selectRow(row);
            grid->scrollToItem(grid->item(row, 0));
            break;
        }
    }
}

void TablePage::edit(bool adding)
{
    const int id = currentId();
    if (!adding && id < 1)
        return;

    const int row = adding ? -1 : grid->selectionModel()->selectedRows().first().row();
    QDialog dialog(this);
    dialog.setWindowTitle(table.title + (adding ? " • новая запись" : " • редактирование"));
    dialog.setMinimumWidth(396);
    auto form = new QFormLayout(&dialog);
    form->setContentsMargins(20, 20, 20, 20);
    form->setVerticalSpacing(9);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    QVector<QWidget *> inputs;
    for (int i = 0; i < table.fields.size(); ++i) {
        const auto &field = table.fields[i];
        const QVariant value = adding ? QVariant()
            : grid->item(row, i + 1)->data(Qt::UserRole);
        QWidget *input = nullptr;
        if (field.kind == Kind::Number) {
            auto spin = new QSpinBox(&dialog);
            spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
            spin->setRange(1, INT_MAX);
            spin->setValue(adding ? 1 : value.toInt());
            input = spin;
        } else if (field.kind == Kind::Text) {
            input = new QLineEdit(value.toString(), &dialog);
        } else {
            auto combo = new QComboBox(&dialog);
            if (field.kind == Kind::Reference) {
                QSqlQuery q;
                if (!q.exec(field.lookup)) {
                    QMessageBox::warning(this, "Справочник", errorText(q.lastError()));
                    return;
                }
                while (q.next())
                    combo->addItem(q.value(1).toString(), q.value(0));
                if (!combo->count()) {
                    QMessageBox::information(this, "Нет записей", "Сначала заполни справочник «" + field.label + "».");
                    return;
                }
            } else {
                for (const auto &status : field.options)
                    combo->addItem(statusLabel(status), status);
            }
            if (!adding)
                combo->setCurrentIndex(combo->findData(value));
            input = combo;
        }
        input->setObjectName(field.name);
        inputs << input;
        form->addRow(field.label, input);
    }
    auto buttons = new QDialogButtonBox;
    auto save = buttons->addButton("Сохранить", QDialogButtonBox::AcceptRole);
    save->setObjectName("primary");
    save->setDefault(true);
    buttons->addButton("Отмена", QDialogButtonBox::RejectRole);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    int savedId = -1;
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        QStringList names, marks, assignments;
        QVariantList values;
        for (int i = 0; i < inputs.size(); ++i) {
            const Field &field = table.fields[i];
            QVariant value;
            if (auto text = qobject_cast<QLineEdit *>(inputs[i]))
                value = text->text().trimmed();
            else if (auto spin = qobject_cast<QSpinBox *>(inputs[i]))
                value = spin->value();
            else
                value = qobject_cast<QComboBox *>(inputs[i])->currentData();
            if (!value.isValid() || value.toString().isEmpty()) {
                QMessageBox::information(&dialog, "Проверка", "Заполни поле «" + field.label + "».");
                inputs[i]->setFocus();
                return;
            }
            names << field.name;
            marks << "?";
            assignments << field.name + " = ?";
            values << value;
        }

        // Имена таблиц и полей заданы в коде. Значения передаются параметрами.
        QString sql;
        if (adding) {
            sql = "INSERT INTO " + table.name + " (" + names.join(", ") + ") VALUES ("
                + marks.join(", ") + ") RETURNING id";
        } else {
            sql = "UPDATE " + table.name + " SET " + assignments.join(", ") + " WHERE id = ? RETURNING id";
            values << id;
        }
        QSqlQuery q;
        if (!q.prepare(sql)) {
            QMessageBox::warning(&dialog, "Подготовка запроса", errorText(q.lastError()));
            return;
        }
        for (const auto &value : values)
            q.addBindValue(value);
        if (!q.exec()) {
            QMessageBox::warning(&dialog, "Ошибка сохранения", errorText(q.lastError()));
            return;
        }
        if (!q.next()) {
            QMessageBox::information(&dialog, "Запись отсутствует", "Обнови таблицу и повтори операцию.");
            dialog.reject();
            return;
        }
        savedId = q.value(0).toInt();
        dialog.accept();
    });
    if (dialog.exec() == QDialog::Accepted)
        reload(savedId);
}

void TablePage::removeRow()
{
    const int id = currentId();
    if (id < 1)
        return;
    QMessageBox confirm(QMessageBox::Question, "Удаление записи",
                        QString("Удалить запись № %1 из таблицы «%2»?").arg(id).arg(table.title),
                        QMessageBox::NoButton, this);
    auto yes = confirm.addButton("Удалить", QMessageBox::DestructiveRole);
    auto no = confirm.addButton("Отмена", QMessageBox::RejectRole);
    confirm.setDefaultButton(no);
    confirm.exec();
    if (confirm.clickedButton() != yes)
        return;

    QSqlQuery q;
    if (!q.prepare("DELETE FROM " + table.name + " WHERE id = ?")) {
        QMessageBox::warning(this, "Подготовка запроса", errorText(q.lastError()));
        return;
    }
    q.addBindValue(id);
    if (!q.exec())
        QMessageBox::warning(this, "Ошибка удаления", errorText(q.lastError()));
    reload();
}
