#include <QApplication>
#include <QMainWindow>
#include <QTabWidget>
#include <QTableWidget>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QMainWindow window;
    window.setWindowTitle("Биллинг интернет-провайдера");
    auto *tabs = new QTabWidget(&window);
    auto addTable = [tabs](const QString &title, const QStringList &columns) {
        auto *table = new QTableWidget(0, columns.size(), tabs);
        table->setHorizontalHeaderLabels(columns);
        tabs->addTab(table, title);
    };
    addTable("Абоненты", {"Лицевой счёт", "ФИО", "Тариф", "Баланс, ₽"});
    addTable("Тарифы", {"Название", "Мбит/с", "Цена, ₽/мес."});
    window.setCentralWidget(tabs);
    window.resize(900, 560);
    window.show();
    return app.exec();
}
