#pragma once

#include <QDate>
#include <QFileInfo>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cstdlib>

namespace textutil {

inline QString canonical(QString text)
{
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    while (text.endsWith('\n'))
        text.chop(1);
    return text;
}

inline QString toFileBytes(const QString& logical)
{
    const QString body = canonical(logical);
    if (body.isEmpty())
        return {};
    return body + '\n';
}

inline int wordCount(const QString& text)
{
    int count = 0;
    bool inWord = false;
    for (const QChar& c : text) {
        const bool wordChar = c.isLetterOrNumber() || c == '\'' || c == QChar(0x2019);
        if (wordChar) {
            if (!inWord) {
                ++count;
                inWord = true;
            }
        } else {
            inWord = false;
        }
    }
    return count;
}

inline QString slugify(QString text)
{
    text = text.trimmed().toLower();
    QString out;
    bool pendingDash = false;
    for (const QChar& c : text) {
        if (c.isLetterOrNumber()) {
            out += c;
            pendingDash = false;
        } else if (!out.isEmpty() && !pendingDash) {
            out += '-';
            pendingDash = true;
        }
    }
    while (out.endsWith('-'))
        out.chop(1);
    if (out.size() > 80)
        out.truncate(80);
    while (out.endsWith('-'))
        out.chop(1);
    if (out.isEmpty())
        out = "page";
    return out;
}

inline QString humanizeStem(QString stem)
{
    stem.replace('-', ' ');
    stem.replace('_', ' ');
    stem = stem.trimmed();
    if (!stem.isEmpty())
        stem[0] = stem[0].toUpper();
    return stem;
}

inline bool isTextExtension(const QString& extension)
{
    const QString ext = extension.toLower();
    return ext == "md" || ext == "markdown" || ext == "txt" || ext == "text";
}

inline bool journalDateFromPath(const QString& relativePath, QDate* date = nullptr)
{
    const QDate parsed = QDate::fromString(QFileInfo(relativePath).completeBaseName(), Qt::ISODate);
    if (!parsed.isValid())
        return false;
    if (date)
        *date = parsed;
    return true;
}

struct ParsedPage {
    bool heading = false;
    bool blankAfterHeading = true;
    QString title;
    QString body;
};

inline ParsedPage parsePage(const QString& disk, const QString& fallbackTitle)
{
    const QString text = canonical(disk);
    ParsedPage parsed;
    if (text.startsWith("# ")) {
        const int newline = text.indexOf('\n');
        const QString first = newline < 0 ? text : text.left(newline);
        parsed.heading = true;
        parsed.title = first.mid(2).trimmed();
        QString rest = newline < 0 ? QString() : text.mid(newline + 1);
        parsed.blankAfterHeading = rest.isEmpty() || rest.startsWith('\n');
        if (rest.startsWith('\n'))
            rest.remove(0, 1);
        parsed.body = canonical(rest);
        if (parsed.title.isEmpty())
            parsed.title = fallbackTitle;
        return parsed;
    }
    parsed.heading = false;
    parsed.title = fallbackTitle;
    parsed.body = text;
    return parsed;
}

inline QString cleanTitle(QString title)
{
    title.replace('\r', ' ');
    title.replace('\n', ' ');
    return title.trimmed();
}

inline QString logicalContent(bool heading, const QString& title, const QString& body, bool blankAfterHeading = true)
{
    if (!heading)
        return canonical(body);
    const QString gap = blankAfterHeading ? QStringLiteral("\n\n") : QStringLiteral("\n");
    return canonical("# " + cleanTitle(title) + gap + canonical(body));
}

inline QString proseText(const QString& disk, const QString& fallbackTitle)
{
    const ParsedPage parsed = parsePage(disk, fallbackTitle);
    return parsed.heading ? parsed.body : canonical(disk);
}

inline QString evolutionSentence(int words, int olderWords, bool isBeginning, bool changed)
{
    if (isBeginning)
        return QString("The beginning. %1 words.").arg(words);
    if (!changed)
        return QString("Unchanged. %1 words.").arg(words);
    if (words == olderWords)
        return QString("Still %1 words. The wording changed.").arg(words);
    if (words > olderWords) {
        return QString("%1 words, %2 more than the previous version.")
            .arg(words)
            .arg(words - olderWords);
    }
    return QString("%1 words, %2 fewer than the previous version.")
        .arg(words)
        .arg(olderWords - words);
}

inline int changeMagnitude(int words, int olderWords, bool isBeginning, bool changed)
{
    if (!changed)
        return 0;
    if (isBeginning)
        return std::max(8, words);
    const int delta = std::abs(words - olderWords);
    if (delta == 0)
        return 8;
    return delta;
}

} // namespace textutil
