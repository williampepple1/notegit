#include "Theme.h"

#include <QPainter>
#include <QPixmap>

namespace theme {

QColor ink()
{
    return QColor("#172028");
}

QColor mist()
{
    return QColor("#5d6f78");
}

QColor band(int indexFromOldest)
{
    static const char* colors[] = {"#1f6a56", "#2a6280", "#6e5428", "#5c4d78", "#7a403f", "#3e6a62"};
    const int count = int(sizeof(colors) / sizeof(colors[0]));
    const int index = indexFromOldest % count;
    return QColor(colors[index < 0 ? 0 : index]);
}

QFont writingFont(int pointSize)
{
    QFont font;
    font.setFamilies({"Sitka Text", "Constantia", "Palatino Linotype", "Georgia", "serif"});
    font.setPointSize(pointSize);
    return font;
}

QFont interfaceFont(int pointSize)
{
    QFont font;
    font.setFamilies({"Bahnschrift", "Segoe UI Variable Text", "Segoe UI", "sans-serif"});
    font.setPointSize(pointSize);
    return font;
}

QPixmap appMark(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    const qreal s = size;
    painter.setBrush(QColor("#1b2830"));
    const qreal inset = s * 2.0 / 64.0;
    painter.drawRoundedRect(QRectF(inset, inset, s - 2 * inset, s - 2 * inset), s * 8.0 / 64.0, s * 8.0 / 64.0);
    const qreal left = s * 16.0 / 64.0;
    const qreal barHeight = qMax(1.0, s * 7.0 / 64.0);
    const qreal top = s * 16.0 / 64.0;
    const qreal step = s * 11.0 / 64.0;
    const int widths[] = {32, 24, 16};
    for (int i = 0; i < 3; ++i) {
        painter.setBrush(band(i));
        painter.drawRect(QRectF(left, top + i * step, s * widths[i] / 64.0, barHeight));
    }
    return pixmap;
}

QIcon appIcon()
{
    QIcon icon;
    const int sizes[] = {16, 20, 24, 32, 40, 48, 64, 256};
    for (int size : sizes)
        icon.addPixmap(appMark(size));
    return icon;
}

QString stylesheet()
{
    return QStringLiteral(R"(
        QMainWindow, QMenuBar {
            background: #1b2830;
            color: #e7eeea;
        }
        QMenuBar::item {
            background: transparent;
            padding: 6px 10px;
        }
        QMenuBar::item:selected {
            background: #243640;
        }
        QMenu {
            background: #f7faf8;
            color: #172028;
            border: 1px solid #c5d1cb;
            padding: 4px 0;
        }
        QMenu::item {
            padding: 6px 22px;
        }
        QMenu::item:selected {
            background: #dfeae6;
        }
        QToolTip {
            background: #1b2830;
            color: #e7eeea;
            border: 1px solid #34515f;
            padding: 4px 6px;
        }
        QWidget#board {
            background: #e7eeea;
            color: #172028;
        }
        QWidget#sheet, QPlainTextEdit, QTextBrowser {
            background: #f7faf8;
            color: #172028;
            selection-background-color: #c9ddd4;
            selection-color: #172028;
        }
        QLineEdit#title {
            background: transparent;
            border: none;
            font-family: "Sitka Display", "Sitka Text", Constantia, Georgia;
            font-size: 22pt;
            padding: 0;
        }
        QPlainTextEdit#editor, QPlainTextEdit#reader, QPlainTextEdit#chronicleBody {
            border: none;
            font-family: "Sitka Text", Constantia, Georgia;
            font-size: 14pt;
        }
        QTextBrowser#diffView {
            border: none;
            background: #f7faf8;
        }
        QLabel#kicker {
            color: #5d6f78;
            font-size: 9pt;
        }
        QLabel#brand {
            color: #f4f7f5;
            font-size: 16pt;
        }
        QLabel#quiet, QLabel#vaultName, QLabel#footer {
            color: #8ea099;
        }
        QWidget#sidebar {
            background: #1b2830;
        }
        QWidget#sidebar QLabel {
            color: #e7eeea;
            background: transparent;
        }
        QWidget#sidebar QLabel#quiet, QWidget#sidebar QLabel#vaultName, QWidget#sidebar QLabel#footer {
            color: #8ea099;
        }
        QWidget#sidebar QLineEdit {
            background: #243640;
            color: #e7eeea;
            border: 1px solid #34515f;
            padding: 6px 8px;
            selection-background-color: #1f6a56;
        }
        QWidget#sidebar QTreeWidget {
            background: transparent;
            color: #e7eeea;
            border: none;
            outline: none;
        }
        QWidget#sidebar QTreeWidget::item {
            padding: 5px 4px;
        }
        QWidget#sidebar QTreeWidget::item:selected {
            background: #1f6a56;
            color: #ffffff;
        }
        QWidget#sidebar QTreeWidget::item:hover:!selected {
            background: #243640;
        }
        QPushButton {
            background: #1f6a56;
            color: #f4f7f5;
            border: none;
            padding: 8px 12px;
        }
        QPushButton:hover {
            background: #19594a;
        }
        QPushButton:disabled {
            background: transparent;
            color: #8ea099;
            border: 1px solid #c5d1cb;
        }
        QWidget#sidebar QPushButton {
            background: #243640;
            color: #e7eeea;
            border: 1px solid #34515f;
            padding: 7px 10px;
        }
        QWidget#sidebar QPushButton:hover {
            background: #2e4654;
        }
        QPushButton#quiet {
            background: transparent;
            color: #1f6a56;
            border: 1px solid #1f6a56;
        }
        QPushButton#quiet:hover {
            background: #e5f2ed;
        }
        QPushButton#segment {
            background: transparent;
            color: #172028;
            border: 1px solid #c5d1cb;
            padding: 5px 10px;
        }
        QPushButton#segment:checked {
            background: #1b2830;
            color: #f4f7f5;
            border: 1px solid #1b2830;
        }
        QSplitter::handle {
            background: #d5e0da;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 10px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #c5d1cb;
            min-height: 24px;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0;
        }
        QScrollBar:horizontal {
            height: 0;
        }
    )");
}

} // namespace theme
