#pragma once
#include "storage.h"
#include <QMainWindow>
#include <memory>
namespace Ui { class MainWindow; }

class MainWindow : public QMainWindow {
public:
    explicit MainWindow(Storage &storage);
    ~MainWindow() override;
private:
    std::unique_ptr<Ui::MainWindow> ui;
    Storage &store;
    void refresh();
    void addTariff();
    void addSubscriber();
};
