#include "qt.h"
#include "theme.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cstring>

// Адаптер Qt Widgets. Все данные и обработчики операций находятся в Go.
static QApplication *app;
static QString utf(const char *s) { return QString::fromUtf8(s); }

void startQt(const char *style) {
    static int argc = 1;
    static char name[] = "DataCenterGoQt";
    static char *argv[] = {name, nullptr};
    app = new QApplication(argc, argv);
    app->setApplicationName("DataCenter");
    applyTheme(*app);
    app->setStyleSheet(utf(style));
}

void stopQt() { delete app; app = nullptr; }

static QWidget *active() {
    if (auto w = QApplication::activeModalWidget()) return w;
    return QApplication::activeWindow();
}

void warning(const char *title, const char *message) {
    QMessageBox::warning(active(), utf(title), utf(message));
}

int confirm(const char *message) {
    QMessageBox box(QMessageBox::Question, "Удаление записи", utf(message),
                    QMessageBox::NoButton, active());
    auto yes = box.addButton("Удалить", QMessageBox::DestructiveRole);
    auto no = box.addButton("Отмена", QMessageBox::RejectRole);
    box.setDefaultButton(no);
    box.exec();
    return box.clickedButton() == yes;
}

struct Form : QDialog {
    QFormLayout *fields = new QFormLayout;
    QVBoxLayout *outer = nullptr;
    QHash<QString, QWidget *> inputs;

    explicit Form(const QString &title, const QString &heading) : QDialog(active()) {
        setWindowTitle(title);
        fields->setVerticalSpacing(9);
        if (heading.isEmpty()) {
            setMinimumWidth(396);
            setLayout(fields);
            fields->setContentsMargins(20, 20, 20, 20);
            fields->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        } else {
            setMinimumWidth(390);
            outer = new QVBoxLayout(this);
            outer->setContentsMargins(22, 20, 22, 18);
            outer->setSpacing(15);
            auto caption = new QLabel(heading);
            caption->setObjectName("title");
            outer->addWidget(caption);
            outer->addLayout(fields);
        }
    }
    void add(const char *key, const char *label, QWidget *input) {
        input->setObjectName(utf(key));
        inputs.insert(utf(key), input);
        fields->addRow(utf(label), input);
    }
};

Form *newForm(const char *title, const char *heading) {
    return new Form(utf(title), utf(heading));
}
void freeForm(Form *d) { delete d; }

void addText(Form *d, const char *key, const char *label, const char *value, int secret) {
    auto line = new QLineEdit(utf(value), d);
    if (secret) line->setEchoMode(QLineEdit::Password);
    d->add(key, label, line);
}

void addNumber(Form *d, const char *key, const char *label, int value, int maximum) {
    auto spin = new QSpinBox(d);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setRange(1, maximum);
    spin->setValue(value);
    d->add(key, label, spin);
}

void addChoice(Form *d, const char *key, const char *label) {
    d->add(key, label, new QComboBox(d));
}

void addOption(Form *d, const char *key, const char *value, const char *label, int selected) {
    auto combo = static_cast<QComboBox *>(d->inputs.value(utf(key)));
    combo->addItem(utf(label), utf(value));
    if (selected) combo->setCurrentIndex(combo->count() - 1);
}

char *readField(Form *d, const char *key) {
    auto input = d->inputs.value(utf(key));
    QString value;
    if (auto line = qobject_cast<QLineEdit *>(input)) value = line->text();
    if (auto spin = qobject_cast<QSpinBox *>(input)) value = QString::number(spin->value());
    if (auto combo = qobject_cast<QComboBox *>(input)) value = combo->currentData().toString();
    const auto bytes = value.toUtf8();
    auto copy = static_cast<char *>(std::malloc(bytes.size() + 1));
    if (copy) std::memcpy(copy, bytes.constData(), bytes.size() + 1);
    return copy;
}

int showForm(Form *d, const char *ok, const char *cancel) {
    auto buttons = new QDialogButtonBox;
    auto submit = buttons->addButton(utf(ok), QDialogButtonBox::AcceptRole);
    submit->setObjectName("primary");
    submit->setDefault(true);
    buttons->addButton(utf(cancel), QDialogButtonBox::RejectRole);
    if (d->outer) d->outer->addWidget(buttons);
    else d->fields->addRow(buttons);
    auto password = qobject_cast<QLineEdit *>(d->inputs.value("password"));
    if (password) password->setFocus();
    QObject::connect(buttons, &QDialogButtonBox::rejected, d, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, d, [d, password] {
        if (goSubmit()) {
            if (password) password->clear();
            d->accept();
        } else if (password) {
            password->selectAll();
            password->setFocus();
        }
    });
    return d->exec() == QDialog::Accepted;
}

struct Page : QWidget {
    QVBoxLayout *layout = new QVBoxLayout(this);
    QHBoxLayout *tools = new QHBoxLayout;
    QTableWidget *grid = new QTableWidget;
    QLabel *counter = new QLabel;
    QLineEdit *search = nullptr;
    QPushButton *edit = nullptr, *remove = nullptr;

    Page() {
        layout->setContentsMargins(0, 12, 0, 0);
        layout->setSpacing(10);
        layout->addLayout(tools);
        counter->setObjectName("note");
        grid->setSelectionBehavior(QAbstractItemView::SelectRows);
        grid->setSelectionMode(QAbstractItemView::SingleSelection);
        grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
        grid->setAlternatingRowColors(true);
        grid->setShowGrid(false);
        grid->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        grid->horizontalHeader()->setStretchLastSection(true);
    }
    int selectedID() const {
        auto list = grid->selectionModel()->selectedRows();
        if (list.isEmpty() || grid->isRowHidden(list.first().row())) return 0;
        return list.first().data().toInt();
    }
    void toggle() {
        bool selected = selectedID() > 0;
        edit->setEnabled(selected);
        remove->setEnabled(selected);
    }
    void filter() {
        QString term = search->text().trimmed();
        int shown = 0;
        for (int i = 0; i < grid->rowCount(); ++i) {
            bool match = term.isEmpty();
            for (int j = 0; j < grid->columnCount() && !match; ++j) {
                auto cell = grid->item(i,j);
                match = cell && (cell->text().contains(term, Qt::CaseInsensitive) ||
                                 cell->toolTip().contains(term, Qt::CaseInsensitive));
            }
            grid->setRowHidden(i, !match);
            if (match) ++shown;
        }
        counter->setText(QString("Показано %1 из %2").arg(shown).arg(grid->rowCount()));
        toggle();
    }
    void clearResult() {
        grid->setRowCount(0);
        grid->setColumnCount(0);
        counter->setText("Выбери запрос и нажми «Выполнить»");
    }
};

struct Window : QMainWindow {
    QTabWidget *tabs = new QTabWidget;
    QVector<Page *> pages;
    QComboBox *selector = nullptr;
    explicit Window(const QString &connection, const QString &hint) {
        setWindowTitle("ЦОД • Учёт серверов и виртуальных машин");
        resize(QSize(1100, 665).boundedTo(screen()->availableGeometry().size() - QSize(40, 70)));
        auto central = new QWidget;
        setCentralWidget(central);
        auto layout = new QVBoxLayout(central);
        layout->setContentsMargins(18, 14, 18, 14);
        layout->setSpacing(14);
        auto top = new QHBoxLayout;
        auto title = new QLabel("Серверы и виртуальные машины");
        title->setObjectName("title");
        top->addWidget(title);
        top->addStretch();
        auto info = new QLabel(connection);
        info->setTextFormat(Qt::PlainText);
        info->setObjectName("connection");
        info->setToolTip(hint);
        top->addWidget(info);
        layout->addLayout(top);
        tabs->setUsesScrollButtons(true);
        layout->addWidget(tabs);
    }
};

Window *newWindow(const char *connection, const char *hint) {
    return new Window(utf(connection), utf(hint));
}
void freeWindow(Window *w) { delete w; }

void addTab(Window *w, const char *title) {
    auto p = new Page;
    const int page = w->pages.size();
    w->pages.append(p);
    w->tabs->addTab(p, utf(title));
    p->search = new QLineEdit;
    p->search->setPlaceholderText("Поиск по таблице");
    p->search->setClearButtonEnabled(true);
    p->search->setMaximumWidth(360);
    p->tools->addWidget(p->search);
    p->tools->addStretch();
    auto button = [p, page](QString name, int action) {
        auto b = new QPushButton(name);
        p->tools->addWidget(b);
        QObject::connect(b, &QPushButton::clicked, p, [p, page, action] {
            goAction(action, page, p->selectedID());
        });
        return b;
    };
    button("Добавить", AddRow)->setObjectName("primary");
    p->edit = button("Изменить", EditRow);
    p->remove = button("Удалить", DeleteRow);
    button("Обновить", Refresh);
    p->layout->addWidget(p->grid);
    p->layout->addWidget(p->counter);
    p->grid->verticalHeader()->hide();
    p->grid->verticalHeader()->setDefaultSectionSize(34);
    QObject::connect(p->search, &QLineEdit::textChanged, p, &Page::filter);
    QObject::connect(p->grid, &QTableWidget::itemSelectionChanged, p, &Page::toggle);
    QObject::connect(p->grid, &QTableWidget::cellDoubleClicked, p, [p,page] {
        goAction(EditRow, page, p->selectedID());
    });
    p->toggle();
}

void addQueriesTab(Window *w) {
    auto p = new Page;
    int page = w->pages.size();
    w->pages.append(p);
    w->tabs->addTab(p, "SQL-запросы");
    auto selector = w->selector = new QComboBox;
    selector->setMinimumContentsLength(20);
    selector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    auto run = new QPushButton("Выполнить");
    run->setObjectName("primary");
    p->tools->addWidget(selector, 1);
    p->tools->addWidget(run);
    auto splitter = new QSplitter(Qt::Vertical);
    auto sql = new QPlainTextEdit;
    sql->setReadOnly(true);
    sql->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    p->grid->verticalHeader()->setDefaultSectionSize(32);
    splitter->addWidget(sql);
    splitter->addWidget(p->grid);
    splitter->setSizes({175, 340});
    p->layout->addWidget(splitter, 1);
    p->layout->addWidget(p->counter);
    QObject::connect(selector, &QComboBox::currentIndexChanged, p, [p,selector,sql] {
        sql->setPlainText(selector->currentData().toString());
        p->clearResult();
    });
    QObject::connect(run, &QPushButton::clicked, p, [p,page,selector] {
        p->clearResult();
        goAction(RunQuery, page, selector->currentIndex());
    });
}

void addQuery(Window *w, const char *title, const char *sql) {
    w->selector->addItem(utf(title), utf(sql));
}

void resetGrid(Window *w, int page, int rows, int cols) {
    auto grid = w->pages[page]->grid;
    const bool first = grid->columnCount() == 0;
    grid->setUpdatesEnabled(false);
    grid->setSortingEnabled(false);
    grid->setRowCount(0);
    grid->setColumnCount(cols);
    if (first && w->pages[page]->search)
        grid->horizontalHeader()->setSortIndicator(0, Qt::AscendingOrder);
    grid->setRowCount(rows);
}
void columnName(Window *w, int page, int col, const char *label) {
    w->pages[page]->grid->setHorizontalHeaderItem(col, new QTableWidgetItem(utf(label)));
}
void putCell(Window *w, int page, int row, int col, const char *value, int numeric, const char *status) {
    auto grid = w->pages[page]->grid;
    auto item = new QTableWidgetItem;
    if (numeric) item->setData(Qt::DisplayRole, utf(value).toInt());
    else item->setText(utf(value));
    if (*status) {
        const auto key = utf(status);
        item->setToolTip(key);
        if (key == "online" || key == "running") {
            auto font = grid->font();
            font.setWeight(QFont::DemiBold);
            item->setFont(font);
        }
    }
    grid->setItem(row, col, item);
}
void finishGrid(Window *w, int page, int selected) {
    auto p = w->pages[page];
    auto grid = p->grid;
    if (p->search) {
        grid->setSortingEnabled(true);
        if (selected > 0) p->search->clear();
        p->filter();
        for (int i = 0; selected > 0 && i < grid->rowCount(); ++i) {
            if (grid->item(i, 0)->text().toInt() != selected) continue;
            grid->selectRow(i);
            grid->scrollToItem(grid->item(i, 0));
            break;
        }
    } else {
        p->counter->setText(QString("Получено строк: %1").arg(grid->rowCount()));
    }
    grid->resizeColumnsToContents();
    grid->setUpdatesEnabled(true);
}

int runWindow(Window *w) {
    QObject::connect(w->tabs, &QTabWidget::currentChanged, w, [w](int page) {
        if (page < 0) return;
        auto p = w->pages[page];
        if (p->search) goAction(Refresh, page, 0);
        else p->clearResult();
    });
    w->show();
    return app->exec();
}
