#pragma once

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QString>

namespace theme {

QColor ink();
QColor mist();
QColor band(int indexFromOldest);
QString stylesheet();
QFont writingFont(int pointSize);
QFont interfaceFont(int pointSize);
QIcon appIcon();

} // namespace theme
