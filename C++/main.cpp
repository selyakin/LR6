#include "db.h"
#include "window.h"
#include "theme.h"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("DataCenter");
    applyTheme(app);

    if (!QSqlDatabase::isDriverAvailable("QPSQL")) {
        QMessageBox::critical(nullptr, "Драйвер PostgreSQL не найден",
            "Выбери системный Qt 6 и установи драйвер в Ubuntu:\n"
            "sudo apt install libqt6sql6-psql");
        return 1;
    }
    auto db = QSqlDatabase::addDatabase("QPSQL");
    if (!login(db))
        return 0;

    Window window;
    window.show();
    return app.exec();
}
