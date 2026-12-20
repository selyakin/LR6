#include "reports.h"
#include "db.h"

#include <QComboBox>
#include <QFile>
#include <QFontDatabase>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QSqlError>
#include <QSqlQueryModel>
#include <QTableView>
#include <QVBoxLayout>

Reports::Reports(QWidget *parent) : QWidget(parent)
{
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 12, 0, 0);
    layout->setSpacing(10);
    auto tools = new QHBoxLayout;
    selector = new QComboBox;
    selector->setMinimumContentsLength(20);
    selector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto run = new QPushButton("Выполнить");
    run->setObjectName("primary");
    tools->addWidget(selector, 1);
    tools->addWidget(run);
    layout->addLayout(tools);

    auto splitter = new QSplitter(Qt::Vertical);
    sqlText = new QPlainTextEdit;
    sqlText->setReadOnly(true);
    sqlText->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    result = new QTableView;
    model = new QSqlQueryModel(this);
    result->setModel(model);
    result->setAlternatingRowColors(true);
    result->setShowGrid(false);
    result->setSelectionBehavior(QAbstractItemView::SelectRows);
    result->verticalHeader()->setDefaultSectionSize(32);
    result->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    result->horizontalHeader()->setStretchLastSection(true);
    splitter->addWidget(sqlText);
    splitter->addWidget(result);
    splitter->setSizes({175, 340});
    layout->addWidget(splitter, 1);
    counter = new QLabel;
    counter->setObjectName("note");
    layout->addWidget(counter);

    connect(selector, &QComboBox::currentIndexChanged, this, [this] {
        sqlText->setPlainText(selector->currentData().toString());
        clearResult();
    });
    connect(run, &QPushButton::clicked, this, &Reports::execute);

    // Начало запроса отмечено комментарием вида «-- 1. Заголовок».
    QFile file(":/sql/queries.sql");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        counter->setText("Не удалось открыть встроенный файл queries.sql");
        run->setEnabled(false);
        return;
    }
    const auto lines = QString::fromUtf8(file.readAll()).split('\n');
    const QRegularExpression header(R"(^--\s*(\d+\.\s+.+)$)");
    QString title, sql;
    auto append = [&] {
        if (!title.isEmpty() && !sql.trimmed().isEmpty())
            selector->addItem(title, sql.trimmed());
    };
    for (const QString &line : lines) {
        auto match = header.match(line);
        if (match.hasMatch()) {
            append();
            title = match.captured(1);
            sql.clear();
        } else {
            sql += line + "\n";
        }
    }
    append();
    if (selector->count() == 0) {
        run->setEnabled(false);
        counter->setText("В файле queries.sql нет нумерованных запросов.");
    }
}

void Reports::clearResult()
{
    model->clear();
    counter->setText("Выбери запрос и нажми «Выполнить»");
}

void Reports::execute()
{
    model->setQuery(selector->currentData().toString());
    if (model->lastError().isValid()) {
        counter->setText("Ошибка выполнения");
        QMessageBox::warning(this, "SQL-запрос", errorText(model->lastError()));
        return;
    }
    while (model->canFetchMore())
        model->fetchMore();
    result->resizeColumnsToContents();
    counter->setText(QString("Получено строк: %1").arg(model->rowCount()));
}
