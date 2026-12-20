#include "window.h"
#include "datacenter.h"
#include "rack.h"
#include "server.h"
#include "operatingsystem.h"
#include "virtualmachine.h"
#include "reports.h"

#include <QLabel>
#include <QSqlDatabase>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QScreen>

Window::Window(QWidget *parent) : QMainWindow(parent)
{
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
    auto db = QSqlDatabase::database();
    auto connection = new QLabel(db.userName() + "  /  " + db.databaseName());
    connection->setTextFormat(Qt::PlainText);
    connection->setObjectName("connection");
    connection->setToolTip(db.hostName() + " • " + QString::number(db.port()));
    top->addWidget(connection);
    layout->addLayout(top);

    auto tabs = new QTabWidget;
    tabs->setUsesScrollButtons(true);
    layout->addWidget(tabs);
    QVector<TablePage *> pages;
    for (const Table &description : {virtualMachines(), servers(), racks(), dataCenters(), operatingSystems()}) {
        auto page = new TablePage(description);
        pages << page;
        tabs->addTab(page, description.title);
    }
    auto reports = new Reports;
    tabs->addTab(reports, "SQL-запросы");
    connect(tabs, &QTabWidget::currentChanged, this, [pages, reports](int index) {
        if (index >= 0 && index < pages.size())
            pages[index]->reload();
        else
            reports->clearResult();
    });
    pages.first()->reload();
}
