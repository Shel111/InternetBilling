#pragma once
#include "facade.h"
#include "report.h"
#include <QMainWindow>
#include <memory>

namespace Ui { class MainWindow; }

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(Storage &storage);
    ~MainWindow() override;
private:
    std::unique_ptr<Ui::MainWindow> ui;
    BillingFacade facade;
    Report report;
    void updateReport();
    void exportReport();
    QList<Tariff> plans;
    QList<Subscriber> people;
    QList<Operation> operations;
    void refresh();
    void filterPeople();
    void showHistory();
    void resetFilters();
    void editTariff(bool editing);
    void editSubscriber(bool editing);
    void toggleArchive();
    void pay();
    void charge();
    void batch();
    void perform(const std::function<QString()> &action);
};
