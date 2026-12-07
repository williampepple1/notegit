#include "GitRepository.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace {

QString readAll(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll());
}

} // namespace

QString GitRepository::gitProgram()
{
    return QStandardPaths::findExecutable("git");
}

GitRepository::GitRepository(QString root)
    : m_root(std::move(root))
{
}

void GitRepository::setRoot(const QString& root)
{
    m_root = root;
}

QString GitRepository::root() const
{
    return m_root;
}

QString GitRepository::briefError(const Result& result)
{
    QString text = result.err.trimmed();
    if (text.isEmpty())
        text = result.out.trimmed();
    QStringList kept;
    const QStringList lines = text.split('\n');
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith("hint:", Qt::CaseInsensitive))
            continue;
        kept.push_back(line);
    }
    text = kept.join(' ');
    if (text.size() > 500)
        text.truncate(500);
    if (text.isEmpty())
        text = "Git could not finish that step.";
    return text;
}

GitRepository::Result GitRepository::run(const QStringList& args) const
{
    Result result;
    const QString program = gitProgram();
    if (program.isEmpty()) {
        result.err = "Git was not found on this computer.";
        return result;
    }
    if (m_root.isEmpty()) {
        result.err = "No vault folder is open.";
        return result;
    }

    QTemporaryFile outFile;
    QTemporaryFile errFile;
    outFile.setAutoRemove(true);
    errFile.setAutoRemove(true);
    if (!outFile.open() || !errFile.open()) {
        result.err = "Could not prepare a temporary file for git.";
        return result;
    }
    const QString outPath = outFile.fileName();
    const QString errPath = errFile.fileName();
    outFile.close();
    errFile.close();

    QProcess process;
    process.setProgram(program);
    process.setWorkingDirectory(m_root);
    QStringList full{"-c", "core.quotepath=false", "-c", "commit.gpgsign=false"};
    full += args;
    process.setArguments(full);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("GIT_TERMINAL_PROMPT", "0");
    env.insert("GCM_INTERACTIVE", "Never");
    process.setProcessEnvironment(env);
    process.setStandardOutputFile(outPath);
    process.setStandardErrorFile(errPath);

    process.start();
    if (!process.waitForStarted(15000)) {
        result.err = "Could not start git.";
        return result;
    }
    if (!process.waitForFinished(60000)) {
        process.kill();
        process.waitForFinished(5000);
        result.err = "Git took too long and was stopped.";
        result.exitCode = -1;
        result.out = readAll(outPath);
        result.err = result.err + "\n" + readAll(errPath);
        return result;
    }

    result.exitCode = process.exitCode();
    result.out = readAll(outPath);
    result.err = readAll(errPath);
    return result;
}

bool GitRepository::init(QString* error)
{
    Result created = run({"init", "-b", "main"});
    if (!created.ok())
        created = run({"init"});
    if (!created.ok()) {
        if (error)
            *error = briefError(created);
        return false;
    }
    run({"config", "core.autocrlf", "false"});
    return true;
}

bool GitRepository::ensureIdentity(const QString& name, const QString& email, QString* error)
{
    const Result existingName = run({"config", "--get", "user.name"});
    if (existingName.out.trimmed().isEmpty()) {
        const QString author = name.trimmed().isEmpty() ? QString("NoteGit") : name.trimmed();
        const Result setName = run({"config", "user.name", author});
        if (!setName.ok()) {
            if (error)
                *error = briefError(setName);
            return false;
        }
    }
    const Result existingEmail = run({"config", "--get", "user.email"});
    if (existingEmail.out.trimmed().isEmpty()) {
        const QString authorEmail = email.trimmed().isEmpty()
            ? QString("notes@notegit.local")
            : email.trimmed();
        const Result setEmail = run({"config", "user.email", authorEmail});
        if (!setEmail.ok()) {
            if (error)
                *error = briefError(setEmail);
            return false;
        }
    }
    return true;
}

bool GitRepository::commitPaths(const QStringList& relativePaths, const QString& message, QString* error)
{
    if (relativePaths.isEmpty()) {
        if (error)
            *error = "Nothing to record.";
        return false;
    }
    QStringList addArgs{"add", "-A", "--"};
    addArgs += relativePaths;
    const Result added = run(addArgs);
    if (!added.ok()) {
        if (error)
            *error = briefError(added);
        return false;
    }
    QStringList commitArgs{"commit", "-m", message, "--"};
    commitArgs += relativePaths;
    const Result committed = run(commitArgs);
    if (!committed.ok()) {
        if (error)
            *error = briefError(committed);
        return false;
    }
    return true;
}

bool GitRepository::isDirty(const QString& relativePath) const
{
    const Result status = run({"status", "--porcelain", "--", relativePath});
    return status.ok() && !status.out.trimmed().isEmpty();
}

bool GitRepository::isTracked(const QString& relativePath) const
{
    const Result listed = run({"ls-files", "--error-unmatch", "--", relativePath});
    return listed.ok();
}

bool GitRepository::removePath(const QString& relativePath, const QString& message, QString* error)
{
    const Result removed = run({"rm", "-f", "--", relativePath});
    if (!removed.ok()) {
        if (error)
            *error = briefError(removed);
        return false;
    }
    const Result committed = run({"commit", "-m", message, "--", relativePath});
    if (!committed.ok()) {
        if (error)
            *error = briefError(committed);
        return false;
    }
    return true;
}

bool GitRepository::movePath(const QString& from, const QString& to, QString* error)
{
    const Result moved = run({"mv", "--", from, to});
    if (!moved.ok()) {
        if (error)
            *error = briefError(moved);
        return false;
    }
    return true;
}

QVector<GitRepository::Revision> GitRepository::revisions(const QString& relativePath, QString* error) const
{
    const Result log = run({"log", "-n", QString::number(historyLimit), "--follow", "--format=%H%x1f%aI%x1f%s", "--name-only", "--",
        relativePath});
    if (!log.ok()) {
        if (error)
            *error = briefError(log);
        return {};
    }

    QString text = log.out;
    text.replace("\r\n", "\n");
    const QStringList lines = text.split('\n');
    QVector<Revision> revisions;
    Revision current;
    bool have = false;
    auto push = [&]() {
        if (!have)
            return;
        if (current.pathAtRevision.isEmpty())
            current.pathAtRevision = relativePath;
        revisions.push_back(current);
        current = {};
        have = false;
    };
    for (const QString& rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty())
            continue;
        if (line.contains(QChar(0x1f))) {
            push();
            const QStringList fields = line.split(QChar(0x1f));
            if (fields.size() >= 3) {
                current.hash = fields.at(0).trimmed();
                current.authored = QDateTime::fromString(fields.at(1).trimmed(), Qt::ISODate);
                current.subject = fields.at(2).trimmed();
                have = !current.hash.isEmpty();
            }
            continue;
        }
        if (have && current.pathAtRevision.isEmpty())
            current.pathAtRevision = QDir::fromNativeSeparators(line);
    }
    push();
    return revisions;
}

QString GitRepository::contentAt(const QString& hash, const QString& pathAtRevision, QString* error) const
{
    const Result shown = run({"show", "--format=", hash + ":" + pathAtRevision});
    if (!shown.ok()) {
        if (error)
            *error = briefError(shown);
        return {};
    }
    if (shown.out.contains(QChar(0))) {
        if (error)
            *error = "That version is not a text page.";
        return {};
    }
    return shown.out;
}

bool GitRepository::existsAtHead(const QString& relativePath) const
{
    return run({"cat-file", "-e", "HEAD:" + relativePath}).ok();
}
