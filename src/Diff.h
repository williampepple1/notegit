#pragma once

#include <QString>
#include <QVector>

struct DiffLine {
    enum class Kind { Same, Added, Removed };
    Kind kind = Kind::Same;
    QString text;
};

QVector<DiffLine> diffLines(const QString& before, const QString& after);
QString diffHtml(const QVector<DiffLine>& lines);
