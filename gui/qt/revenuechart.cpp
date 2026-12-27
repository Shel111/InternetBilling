#include "qt_converters.h"
#include "revenuechart.h"
#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>
#include <QLocale>

namespace
{
QString rub(qint64 value)
{
    return QLocale().toString(value / 100.0, 'f', 2) + " ₽";
}
} // namespace

RevenueChart::RevenueChart(QWidget* parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void RevenueChart::setSeries(const std::vector<Bucket>& buckets)
{
    data = buckets;
    update();
}

int RevenueChart::margin() const
{
    return qMin(width() / 3, 92);
}

bool RevenueChart::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip && !data.empty())
    {
        auto* help = static_cast<QHelpEvent*>(event);
        const int x = help->pos().x() - margin();
        const int w = width() - margin() - 10;
        if (x >= 0 && x < w)
        {
            const auto& b = data.at(x * data.size() / w);
            QToolTip::showText(help->globalPos(),
                               qt(b.first).toString("dd.MM.yyyy") + " — " +
                                   qt(b.last).toString("dd.MM.yyyy") + "\nПлатежи: " + rub(b.paid) +
                                   "\nНачисления: " + rub(b.charged),
                               this);
            return true;
        }
    }
    return QWidget::event(event);
}

void RevenueChart::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    const QColor teal("#087d75"), blue("#526bc0"), ink("#253f55");
    p.setPen(ink);
    p.fillRect(12, 12, 10, 10, teal);
    p.drawText(29, 22, "Платежи");
    p.fillRect(136, 12, 10, 10, blue);
    p.drawText(153, 22, "Начисления");
    std::int64_t peak = 0;
    for (const auto& b : data)
        peak = qMax(peak, qMax(b.paid, b.charged));
    if (peak == 0)
    {
        p.drawText(rect(), Qt::AlignCenter, "Нет сумм за выбранные даты");
        return;
    }
    const int left = margin(), bottom = height() - 30, h = bottom - 40;
    const double step = double(width() - left - 10) / data.size();
    QFont small = font();
    small.setPointSize(8);
    p.setFont(small);
    for (int i = 0; i <= 2; ++i)
    {
        const int y = bottom - h * i / 2;
        p.setPen(QColor("#deebef"));
        p.drawLine(left, y, width() - 8, y);
        p.setPen(ink);
        p.drawText(0, y - 10, left - 6, 20, Qt::AlignRight | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(rub(peak / 2 * i + (i == 2 ? peak % 2 : 0)), Qt::ElideRight,
                                              left - 6));
    }
    const int stride = qMax(1, int(qCeil(62 / step)));
    for (int i = 0; i < static_cast<int>(data.size()); ++i)
    {
        const auto& b = data.at(i);
        const double x = left + step * (i + 0.5);
        const double bar = qMin(28.0, step * 0.36);
        const double a = h * double(b.paid) / peak, c = h * double(b.charged) / peak;
        p.fillRect(QRectF(x - bar - 1, bottom - a, bar, a), teal);
        p.fillRect(QRectF(x + 1, bottom - c, bar, c), blue);
        if (i % stride == 0)
            p.drawText(qMin(int(x) - 30, width() - 60), bottom + 3, 60, 21, Qt::AlignCenter,
                       qt(b.first).toString("dd.MM.yy"));
    }
}
