#include "Diff.h"

#include <QStringList>
#include <algorithm>
#include <vector>

namespace {

QVector<DiffLine> diffMiddle(const QStringList& a, const QStringList& b)
{
    const int n = a.size();
    const int m = b.size();
    QVector<DiffLine> out;
    if (n == 0 && m == 0)
        return out;

    const long long cells = static_cast<long long>(n) * static_cast<long long>(m);
    if (cells > 250000) {
        for (const QString& line : a)
            out.push_back({DiffLine::Kind::Removed, line});
        for (const QString& line : b)
            out.push_back({DiffLine::Kind::Added, line});
        return out;
    }

    std::vector<int> dp(static_cast<size_t>(n + 1) * static_cast<size_t>(m + 1), 0);
    auto at = [m](int i, int j) { return static_cast<size_t>(i) * static_cast<size_t>(m + 1) + static_cast<size_t>(j); };
    for (int i = n - 1; i >= 0; --i) {
        for (int j = m - 1; j >= 0; --j) {
            if (a.at(i) == b.at(j))
                dp[at(i, j)] = dp[at(i + 1, j + 1)] + 1;
            else
                dp[at(i, j)] = std::max(dp[at(i + 1, j)], dp[at(i, j + 1)]);
        }
    }

    int i = 0;
    int j = 0;
    while (i < n && j < m) {
        if (a.at(i) == b.at(j)) {
            out.push_back({DiffLine::Kind::Same, a.at(i)});
            ++i;
            ++j;
        } else if (dp[at(i + 1, j)] >= dp[at(i, j + 1)]) {
            out.push_back({DiffLine::Kind::Removed, a.at(i)});
            ++i;
        } else {
            out.push_back({DiffLine::Kind::Added, b.at(j)});
            ++j;
        }
    }
    while (i < n) {
        out.push_back({DiffLine::Kind::Removed, a.at(i)});
        ++i;
    }
    while (j < m) {
        out.push_back({DiffLine::Kind::Added, b.at(j)});
        ++j;
    }
    return out;
}

} // namespace

QVector<DiffLine> diffLines(const QString& before, const QString& after)
{
    const QStringList a = before.split('\n');
    const QStringList b = after.split('\n');

    int prefix = 0;
    const int shared = std::min(a.size(), b.size());
    while (prefix < shared && a.at(prefix) == b.at(prefix))
        ++prefix;

    int aEnd = a.size() - 1;
    int bEnd = b.size() - 1;
    while (aEnd >= prefix && bEnd >= prefix && a.at(aEnd) == b.at(bEnd)) {
        --aEnd;
        --bEnd;
    }

    QStringList aMid;
    QStringList bMid;
    for (int i = prefix; i <= aEnd; ++i)
        aMid.push_back(a.at(i));
    for (int j = prefix; j <= bEnd; ++j)
        bMid.push_back(b.at(j));

    QVector<DiffLine> out;
    out.reserve(a.size() + b.size());
    for (int i = 0; i < prefix; ++i)
        out.push_back({DiffLine::Kind::Same, a.at(i)});
    out += diffMiddle(aMid, bMid);
    for (int i = aEnd + 1; i < a.size(); ++i)
        out.push_back({DiffLine::Kind::Same, a.at(i)});
    return out;
}

QString diffHtml(const QVector<DiffLine>& lines)
{
    QString html;
    html += "<div style='font-family:\"Cascadia Mono\",\"Consolas\",monospace;font-size:10.5pt;line-height:1.45'>";
    for (const DiffLine& line : lines) {
        QString background = "transparent";
        QString color = "#172028";
        QString marker = "&nbsp;";
        if (line.kind == DiffLine::Kind::Added) {
            background = "#d5ebe3";
            color = "#14382e";
            marker = "+";
        } else if (line.kind == DiffLine::Kind::Removed) {
            background = "#f4ddd8";
            color = "#5c2c28";
            marker = "−";
        }
        html += "<div style='background:" + background + ";color:" + color
            + ";white-space:pre-wrap;padding:1px 8px'>" + marker + " "
            + line.text.toHtmlEscaped() + "</div>";
    }
    html += "</div>";
    return html;
}
