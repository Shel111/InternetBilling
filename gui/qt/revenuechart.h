#pragma once
#include <QWidget>
#include "report.h"

class RevenueChart final : public QWidget
{
  public:
    explicit RevenueChart(QWidget* parent = nullptr);
    void setSeries(const std::vector<Bucket>& buckets);

  protected:
    void paintEvent(QPaintEvent*) override;
    bool event(QEvent*) override;

  private:
    std::vector<Bucket> data;
    int margin() const;
};
