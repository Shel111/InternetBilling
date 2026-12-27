#pragma once
#include "domain.h"
#include <QDate>
#include <QString>

inline QString qt(const std::string& value)
{
    return QString::fromStdString(value);
}
inline QDate qt(Date d)
{
    return QDate(int(d.year()), unsigned(d.month()), unsigned(d.day()));
}
inline Date nativeDate(QDate d)
{
    return std::chrono::year(d.year()) / d.month() / d.day();
}
