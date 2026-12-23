#include "demo.h"
#include "services.h"
#include <QSqlQuery>
#include <stdexcept>

void loadDemo(QSqlDatabase db)
{
    if (db.databaseName() != ":memory:")
        throw std::invalid_argument("Для примеров требуется временная база.");
    Storage data(db);
    if (!data.tariffs().isEmpty())
        throw std::invalid_argument("Временная база уже заполнена.");
    data.addTariff({0, "Дом 100", 100, 55000});
    data.addTariff({0, "Дом 300", 300, 79000});
    data.addTariff({0, "Почасовой", 50, 500, Kind::Hour});
    data.addTariff({0, "Трафик", 150, 1000, Kind::Traffic});
    const auto plans = data.tariffs();
    const QStringList names{"Анна Лескова", "Иван Зорин", "Олег Лукин", "Мария Соколова",
        "Ольга Борисова", "Пётр Крылов", "Игорь Белов", "Алёна Орлова", "Фёдор Гуров",
        "Елена Мельник", "Глеб Панов", "Ирина Миронова", "Денис Ким", "Вера Громова",
        "Юрий Лапин", "Антон Котов", "Алиса Павлова", "Нина Власова", "Вадим Жуков",
        "Ольга Нечаева", "Лев Маслов", "Карина Зуева", "Виктор Егоров", "Зоя Романова"};
    PaymentService payments(data);
    BillingService billing(data);
    const auto today = QDate::currentDate();
    for (int i = 0; i < names.size(); ++i) {
        const auto plan = plans.at((i % 10) < 4 ? 0 : (i % 10) < 7 ? 1 : (i % 10) < 9 ? 2 : 3);
        const auto account = QString::number(10001 + i);
        data.addSubscriber({account, names.at(i), plan.id, 0, {}, "ул. Примерная, " + QString::number(i+1)});
        payments.pay(account, i % 6 == 0 ? 10000 : 100000 + (i % 4) * 7500, "Карта");
        const auto day = today.addDays(-((23-i) % 14));
        billing.charge({account, day, 3000 + i * 75}, plan);
        // Исторические даты нужны только для демонстрационного графика.
        QSqlQuery q(db);
        q.prepare("UPDATE operations SET created=? WHERE account=?");
        q.addBindValue(day.toString(Qt::ISODate) + "T12:00:00");
        q.addBindValue(account);
        if (!q.exec())
            throw std::runtime_error("Не удалось подготовить историю примеров.");
        q.prepare("UPDATE subscribers SET registered=? WHERE account=?");
        q.addBindValue(day.addDays(-30).toString(Qt::ISODate));
        q.addBindValue(account);
        if (!q.exec())
            throw std::runtime_error("Не удалось указать дату подключения.");
    }
}
