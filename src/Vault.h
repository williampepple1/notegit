#pragma once

#include "GitRepository.h"

#include <QDate>
#include <QString>
#include <QVector>

class Vault {
public:
    enum class PageKind { Journal, Note, Text };

    struct Page {
        QString relativePath;
        QString title;
        PageKind kind = PageKind::Note;
        QDate journalDate;
    };

    bool isOpen() const;
    QString root() const;
    QString name() const;

    bool createNew(const QString& parentDirectory, const QString& vaultName, const QString& authorName, QString* error);
    bool openExisting(const QString& directory, const QString& fallbackAuthor, QString* error);
    bool startHistory(const QString& directory, const QString& vaultName, const QString& authorName, QString* error);

    QVector<Page> pages(QString* error) const;
    QString readWorkingCopy(const QString& relativePath, QString* error) const;
    bool writeWorkingCopy(const QString& relativePath, const QString& content, QString* error);
    bool headContent(const QString& relativePath, QString* content, bool* tracked, QString* error) const;

    bool recordVersion(const QString& relativePath, const QString& content, const QString& message, QString* error);
    bool recordRename(const QString& from, const QString& to, const QString& content, const QString& message, QString* error);
    bool renamePage(const QString& from, const QString& to, QString* error);
    bool deletePage(const QString& relativePath, const QString& message, QString* error);

    QVector<GitRepository::Revision> revisions(const QString& relativePath, QString* error) const;
    QString contentAt(const QString& hash, const QString& pathAtRevision, QString* error) const;

    QString createJournal(const QDate& date, bool* alreadyExisted, QString* error);
    QString createWrittenPage(const QString& title, bool textFile, QString* error);
    QString uniquePath(const QString& preferredRelativePath, const QString& exceptRelativePath) const;

    static bool looksLikeRepository(const QString& directory);

private:
    bool prepareOpened(const QString& directory, const QString& fallbackAuthor, QString* error);
    void restoreBinding(const QString& root, const QString& name);
    bool writeMarker(const QString& vaultName, QString* error) const;
    QString absoluteInside(const QString& relativePath, QString* error) const;
    QString cleanRelative(const QString& relativePath) const;
    QVector<QString> listTextFiles() const;
    QString fallbackTitleFor(const QString& relativePath) const;

    QString m_root;
    QString m_name;
    GitRepository m_git;
};
