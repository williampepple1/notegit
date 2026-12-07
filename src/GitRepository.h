#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

class GitRepository {
public:
    struct Result {
        int exitCode = -1;
        QString out;
        QString err;
        bool ok() const { return exitCode == 0; }
    };

    struct Revision {
        QString hash;
        QString pathAtRevision;
        QDateTime authored;
        QString subject;
    };

    static constexpr int historyLimit = 400;

    static QString gitProgram();

    explicit GitRepository(QString root = {});

    void setRoot(const QString& root);
    QString root() const;

    Result run(const QStringList& args) const;
    bool init(QString* error);
    bool ensureIdentity(const QString& name, const QString& email, QString* error);
    bool commitPaths(const QStringList& relativePaths, const QString& message, QString* error);
    bool isDirty(const QString& relativePath) const;
    bool isTracked(const QString& relativePath) const;
    bool removePath(const QString& relativePath, const QString& message, QString* error);
    bool movePath(const QString& from, const QString& to, QString* error);
    QVector<Revision> revisions(const QString& relativePath, QString* error) const;
    QString contentAt(const QString& hash, const QString& pathAtRevision, QString* error) const;
    bool existsAtHead(const QString& relativePath) const;

    static QString briefError(const Result& result);

private:
    QString m_root;
};
