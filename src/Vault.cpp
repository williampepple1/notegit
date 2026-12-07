#include "Vault.h"

#include "TextUtil.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <functional>

namespace {

QString authorEmail(const QString& name)
{
    QString local = textutil::slugify(name);
    if (local == "page")
        local = "notes";
    return local + "@notegit.local";
}

bool isSkippedDirectory(const QString& name)
{
    static const QStringList blocked{
        ".git", "node_modules", "build", "dist", "venv", ".venv", ".cache", "out", "target"};
    if (name.startsWith('.'))
        return true;
    return blocked.contains(name, Qt::CaseInsensitive);
}

} // namespace

bool Vault::isOpen() const
{
    return !m_root.isEmpty();
}

QString Vault::root() const
{
    return m_root;
}

QString Vault::name() const
{
    return m_name;
}

bool Vault::looksLikeRepository(const QString& directory)
{
    return QFileInfo::exists(QDir(directory).filePath(".git"));
}

QString Vault::cleanRelative(const QString& relativePath) const
{
    QString cleaned = relativePath;
    cleaned.replace('\\', '/');
    while (cleaned.startsWith("./"))
        cleaned.remove(0, 2);
    return cleaned;
}

QString Vault::absoluteInside(const QString& relativePath, QString* error) const
{
    const QString cleaned = cleanRelative(relativePath);
    const QStringList parts = cleaned.split('/', Qt::SkipEmptyParts);
    if (cleaned.isEmpty() || cleaned.startsWith('/') || parts.contains("..") || QDir::isAbsolutePath(cleaned)) {
        if (error)
            *error = "That path is outside the vault.";
        return {};
    }

    auto norm = [](QString path) {
        path = QDir::cleanPath(path);
#ifdef Q_OS_WIN
        path = path.toLower();
#endif
        return path;
    };
    const QString absolute = norm(QDir(m_root).absoluteFilePath(cleaned));
    const QString root = norm(QDir(m_root).absolutePath());
    if (absolute != root && !absolute.startsWith(root + "/")) {
        if (error)
            *error = "That path is outside the vault.";
        return {};
    }
    return QDir(m_root).absoluteFilePath(cleaned);
}

bool Vault::writeMarker(const QString& vaultName, QString* error) const
{
    QJsonObject object;
    object.insert("format", 1);
    object.insert("name", vaultName);
    object.insert("created", QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    const QString path = QDir(m_root).filePath(".notegit.json");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = "Could not write the vault marker.";
        return false;
    }
    file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error)
            *error = "Could not write the vault marker.";
        return false;
    }
    return true;
}

void Vault::restoreBinding(const QString& root, const QString& name)
{
    m_root = root;
    m_name = name;
    m_git.setRoot(root);
}

bool Vault::prepareOpened(const QString& directory, const QString& fallbackAuthor, QString* error)
{
    const QString previousRoot = m_root;
    const QString previousName = m_name;
    m_root = QDir(directory).absolutePath();
    m_git.setRoot(m_root);
    if (!m_git.ensureIdentity(fallbackAuthor, authorEmail(fallbackAuthor), error)) {
        restoreBinding(previousRoot, previousName);
        return false;
    }

    m_name = QFileInfo(m_root).fileName();
    QFile marker(QDir(m_root).filePath(".notegit.json"));
    if (marker.open(QIODevice::ReadOnly)) {
        const QJsonObject object = QJsonDocument::fromJson(marker.readAll()).object();
        const QString stored = object.value("name").toString().trimmed();
        if (!stored.isEmpty())
            m_name = stored;
    }
    return true;
}

bool Vault::createNew(const QString& parentDirectory, const QString& vaultName, const QString& authorName, QString* error)
{
    const QString trimmedName = vaultName.trimmed().isEmpty() ? QString("Notes") : vaultName.trimmed();
    QString folder = textutil::slugify(trimmedName);
    if (folder == "page")
        folder = "notes";
    QDir parent(parentDirectory);
    if (!parent.exists() && !parent.mkpath(".")) {
        if (error)
            *error = "Could not create the parent folder.";
        return false;
    }
    QString root = parent.filePath(folder);
    if (QFileInfo::exists(root)) {
        for (int i = 2;; ++i) {
            const QString candidate = parent.filePath(folder + "-" + QString::number(i));
            if (!QFileInfo::exists(candidate)) {
                root = candidate;
                break;
            }
        }
    }
    if (!QDir().mkpath(root)) {
        if (error)
            *error = "Could not create the vault folder.";
        return false;
    }

    const QString previousRoot = m_root;
    const QString previousName = m_name;
    m_root = QDir(root).absolutePath();
    m_git.setRoot(m_root);
    if (!m_git.init(error)
        || !m_git.ensureIdentity(authorName, authorEmail(authorName), error)
        || !writeMarker(trimmedName, error)
        || !m_git.commitPaths({".notegit.json"}, "Started history", error)) {
        restoreBinding(previousRoot, previousName);
        return false;
    }
    m_name = trimmedName;
    return true;
}

bool Vault::openExisting(const QString& directory, const QString& fallbackAuthor, QString* error)
{
    if (!looksLikeRepository(directory)) {
        if (error)
            *error = "That folder has no history yet.";
        return false;
    }
    return prepareOpened(directory, fallbackAuthor, error);
}

bool Vault::startHistory(const QString& directory, const QString& vaultName, const QString& authorName, QString* error)
{
    if (looksLikeRepository(directory))
        return openExisting(directory, authorName, error);

    const QString previousRoot = m_root;
    const QString previousName = m_name;
    m_root = QDir(directory).absolutePath();
    m_git.setRoot(m_root);
    if (!m_git.init(error)) {
        restoreBinding(previousRoot, previousName);
        return false;
    }
    if (!m_git.ensureIdentity(authorName, authorEmail(authorName), error)) {
        restoreBinding(previousRoot, previousName);
        return false;
    }

    const QString trimmedName = vaultName.trimmed().isEmpty() ? QFileInfo(m_root).fileName() : vaultName.trimmed();
    if (!writeMarker(trimmedName, error)) {
        restoreBinding(previousRoot, previousName);
        return false;
    }

    const QVector<QString> files = listTextFiles();
    for (const QString& relative : files) {
        QString readError;
        const QString disk = readWorkingCopy(relative, &readError);
        if (!readError.isEmpty())
            continue;
        const QString normalized = textutil::toFileBytes(textutil::canonical(disk));
        if (!writeWorkingCopy(relative, normalized, error)) {
            restoreBinding(previousRoot, previousName);
            return false;
        }
    }

    QStringList paths{".notegit.json"};
    for (const QString& relative : files)
        paths.push_back(relative);
    if (!m_git.commitPaths(paths, "Started history", error)) {
        restoreBinding(previousRoot, previousName);
        return false;
    }
    m_name = trimmedName;
    return true;
}

QVector<QString> Vault::listTextFiles() const
{
    QVector<QString> files;
    const std::function<void(const QDir&, const QString&)> walk = [&](const QDir& dir, const QString& prefix) {
        const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo& info : entries) {
            if (info.isDir()) {
                if (isSkippedDirectory(info.fileName()))
                    continue;
                walk(QDir(info.absoluteFilePath()), prefix + info.fileName() + "/");
                continue;
            }
            if (!textutil::isTextExtension(info.suffix()))
                continue;
            if (info.fileName().startsWith('.'))
                continue;
            files.push_back(prefix + info.fileName());
        }
    };
    walk(QDir(m_root), {});
    return files;
}

QString Vault::fallbackTitleFor(const QString& relativePath) const
{
    QDate date;
    if (textutil::journalDateFromPath(relativePath, &date))
        return QLocale::system().toString(date, "d MMMM yyyy");
    return textutil::humanizeStem(QFileInfo(relativePath).completeBaseName());
}

QVector<Vault::Page> Vault::pages(QString* error) const
{
    Q_UNUSED(error);
    QVector<Page> found;
    const QVector<QString> files = listTextFiles();
    found.reserve(files.size());
    for (const QString& relative : files) {
        QString readError;
        const QString disk = readWorkingCopy(relative, &readError);
        Page page;
        page.relativePath = relative;
        const QString fallback = fallbackTitleFor(relative);
        const textutil::ParsedPage parsed = textutil::parsePage(disk, fallback);
        page.title = parsed.title.isEmpty() ? fallback : parsed.title;
        if (textutil::journalDateFromPath(relative, &page.journalDate))
            page.kind = PageKind::Journal;
        else if (QFileInfo(relative).suffix().compare("txt", Qt::CaseInsensitive) == 0
            || QFileInfo(relative).suffix().compare("text", Qt::CaseInsensitive) == 0)
            page.kind = PageKind::Text;
        else
            page.kind = PageKind::Note;
        found.push_back(page);
    }
    return found;
}

QString Vault::readWorkingCopy(const QString& relativePath, QString* error) const
{
    const QString absolute = absoluteInside(relativePath, error);
    if (absolute.isEmpty())
        return {};
    QFile file(absolute);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = "Could not read " + relativePath + ".";
        return {};
    }
    const QByteArray data = file.readAll();
    if (data.size() > 1500000) {
        if (error)
            *error = "That page is too large to open here.";
        return {};
    }
    if (data.contains('\0')) {
        if (error)
            *error = "That file is not plain text.";
        return {};
    }
    return QString::fromUtf8(data);
}

bool Vault::writeWorkingCopy(const QString& relativePath, const QString& content, QString* error)
{
    const QString absolute = absoluteInside(relativePath, error);
    if (absolute.isEmpty())
        return false;
    QDir().mkpath(QFileInfo(absolute).absolutePath());
    QSaveFile file(absolute);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = "Could not write " + relativePath + ".";
        return false;
    }
    file.write(content.toUtf8());
    if (!file.commit()) {
        if (error)
            *error = "Could not write " + relativePath + ".";
        return false;
    }
    return true;
}

bool Vault::headContent(const QString& relativePath, QString* content, bool* tracked, QString* error) const
{
    if (error)
        error->clear();
    const QString relative = cleanRelative(relativePath);
    if (!m_git.existsAtHead(relative)) {
        if (tracked)
            *tracked = false;
        if (content)
            content->clear();
        return true;
    }
    QString localError;
    const QString disk = m_git.contentAt("HEAD", relative, &localError);
    if (!localError.isEmpty()) {
        if (error)
            *error = localError;
        return false;
    }
    if (tracked)
        *tracked = true;
    if (content)
        *content = disk;
    return true;
}

bool Vault::recordVersion(const QString& relativePath, const QString& content, const QString& message, QString* error)
{
    if (!writeWorkingCopy(relativePath, content, error))
        return false;
    const QString trimmed = message.trimmed().isEmpty() ? QString("Updated") : message.trimmed();
    return m_git.commitPaths({cleanRelative(relativePath)}, trimmed, error);
}

bool Vault::recordRename(const QString& from, const QString& to, const QString& content, const QString& message, QString* error)
{
    const QString source = cleanRelative(from);
    const QString dest = cleanRelative(to);
    if (source == dest)
        return recordVersion(dest, content, message, error);
    if (!writeWorkingCopy(source, content, error))
        return false;
    const bool tracked = m_git.isTracked(source);
    if (!renamePage(source, dest, error))
        return false;
    if (!writeWorkingCopy(dest, content, error))
        return false;
    const QString trimmed = message.trimmed().isEmpty() ? QString("Renamed") : message.trimmed();
    if (!tracked)
        return m_git.commitPaths({dest}, trimmed, error);

    const GitRepository::Result added = m_git.run({"add", "-A", "--", dest});
    if (!added.ok()) {
        if (error)
            *error = GitRepository::briefError(added);
        return false;
    }
    const GitRepository::Result committed = m_git.run({"commit", "-m", trimmed, "--", source, dest});
    if (!committed.ok()) {
        if (error)
            *error = GitRepository::briefError(committed);
        return false;
    }
    return true;
}

bool Vault::renamePage(const QString& from, const QString& to, QString* error)
{
    const QString source = cleanRelative(from);
    const QString dest = cleanRelative(to);
    if (source == dest)
        return true;
    const QString sourceAbs = absoluteInside(source, error);
    const QString destAbs = absoluteInside(dest, error);
    if (sourceAbs.isEmpty() || destAbs.isEmpty())
        return false;
    if (QFileInfo::exists(destAbs)) {
        if (error)
            *error = "A page with that name already exists.";
        return false;
    }
    QDir().mkpath(QFileInfo(destAbs).absolutePath());
    if (m_git.isTracked(source))
        return m_git.movePath(source, dest, error);
    if (!QFile::rename(sourceAbs, destAbs)) {
        if (error)
            *error = "Could not rename the page.";
        return false;
    }
    return true;
}

bool Vault::deletePage(const QString& relativePath, const QString& message, QString* error)
{
    const QString relative = cleanRelative(relativePath);
    if (!m_git.isTracked(relative)) {
        const QString absolute = absoluteInside(relative, error);
        if (absolute.isEmpty())
            return false;
        if (QFileInfo::exists(absolute) && !QFile::remove(absolute)) {
            if (error)
                *error = "Could not delete the page.";
            return false;
        }
        return true;
    }
    const QString trimmed = message.trimmed().isEmpty() ? QString("Deleted a page") : message.trimmed();
    return m_git.removePath(relative, trimmed, error);
}

QVector<GitRepository::Revision> Vault::revisions(const QString& relativePath, QString* error) const
{
    return m_git.revisions(cleanRelative(relativePath), error);
}

QString Vault::contentAt(const QString& hash, const QString& pathAtRevision, QString* error) const
{
    return m_git.contentAt(hash, cleanRelative(pathAtRevision), error);
}

QString Vault::uniquePath(const QString& preferredRelativePath, const QString& exceptRelativePath) const
{
    const QString preferred = cleanRelative(preferredRelativePath);
    const QString except = cleanRelative(exceptRelativePath);
    auto samePath = [](const QString& left, const QString& right) {
#ifdef Q_OS_WIN
        return left.compare(right, Qt::CaseInsensitive) == 0;
#else
        return left == right;
#endif
    };
    if (samePath(preferred, except))
        return except;
    auto occupied = [&](const QString& relative) {
        if (samePath(relative, except))
            return false;
        return QFileInfo::exists(QDir(m_root).filePath(relative));
    };
    if (!occupied(preferred))
        return preferred;

    const QFileInfo info(preferred);
    const QString ext = info.suffix().isEmpty() ? QString() : "." + info.suffix();
    QString stem = info.completeBaseName();
    QString dir = QDir::fromNativeSeparators(info.path());
    if (dir == ".")
        dir.clear();
    else if (!dir.endsWith('/'))
        dir += '/';
    for (int i = 2;; ++i) {
        const QString candidate = dir + stem + "-" + QString::number(i) + ext;
        if (!occupied(candidate))
            return candidate;
    }
}

QString Vault::createJournal(const QDate& date, bool* alreadyExisted, QString* error)
{
    const QString relative = QString("journal/%1/%2.md").arg(date.year()).arg(date.toString(Qt::ISODate));
    const QString absolute = absoluteInside(relative, error);
    if (absolute.isEmpty())
        return {};
    if (QFileInfo::exists(absolute)) {
        if (alreadyExisted)
            *alreadyExisted = true;
        return relative;
    }
    if (alreadyExisted)
        *alreadyExisted = false;
    const QString title = QLocale::system().toString(date, "d MMMM yyyy");
    const QString content = textutil::toFileBytes("# " + title);
    if (!writeWorkingCopy(relative, content, error))
        return {};
    return relative;
}

QString Vault::createWrittenPage(const QString& title, bool textFile, QString* error)
{
    const QString cleaned = textutil::cleanTitle(title);
    if (cleaned.isEmpty()) {
        if (error)
            *error = "Give the page a title.";
        return {};
    }
    const QString extension = textFile ? "txt" : "md";
    const QString preferred = "notes/" + textutil::slugify(cleaned) + "." + extension;
    const QString relative = uniquePath(preferred, {});
    const QString content = textutil::toFileBytes("# " + cleaned);
    if (!writeWorkingCopy(relative, content, error))
        return {};
    return relative;
}
