#pragma once
#include "facade.h"
#include "report.h"
#include <QMainWindow>
#include <memory>

namespace Ui
{
class MainWindow;
}

class MainWindow : public QMainWindow
{
  public:
    explicit MainWindow(IStorage& storage);
    ~MainWindow() override;

  private:
    std::unique_ptr<Ui::MainWindow> ui;
    BillingFacade facade;
    Report report;
    void updateReport();
    void exportReport();
    std::vector<Tariff> plans;
    std::vector<Subscriber> people;
    std::vector<Operation> operations;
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
    void perform(const std::function<QString()>& action);
};
