#include "Diff.h"
#include "TextUtil.h"
#include "Vault.h"

#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>

#include <iostream>

namespace {

int g_failures = 0;

void check(bool condition, const QString& message)
{
    if (condition) {
        std::cout << "ok  " << message.toStdString() << std::endl;
        return;
    }
    std::cout << "FAIL " << message.toStdString() << std::endl;
    ++g_failures;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    check(textutil::slugify("Cities I Like") == "cities-i-like", "slugify keeps words");
    check(textutil::wordCount("I don't know") == 3, "word count keeps apostrophes");
    check(textutil::canonical("a\r\n\n") == "a", "canonical strips trailing breaks");

    const textutil::ParsedPage parsed = textutil::parsePage("# Cities\n\nBy the sea.\n", "Fallback");
    check(parsed.heading && parsed.title == "Cities" && parsed.body == "By the sea.", "parse a heading page");
    check(textutil::logicalContent(true, "Cities", "By the sea.") == "# Cities\n\nBy the sea.", "compose round trip");
    const textutil::ParsedPage tight = textutil::parsePage("# Cities\nBy the sea.\n", "Fallback");
    check(tight.heading && !tight.blankAfterHeading && tight.body == "By the sea.", "single newline heading");
    check(textutil::logicalContent(true, tight.title, tight.body, tight.blankAfterHeading) == "# Cities\nBy the sea.",
        "imported heading stays put");

    const QVector<DiffLine> diff = diffLines("one\ntwo\nthree", "one\n2\nthree");
    check(diff.size() == 4, "diff marks the replaced line");
    check(diff.at(0).kind == DiffLine::Kind::Same && diff.at(0).text == "one", "diff keeps the prefix");
    check(diff.at(1).kind == DiffLine::Kind::Removed && diff.at(1).text == "two", "diff removes the old line");
    check(diff.at(2).kind == DiffLine::Kind::Added && diff.at(2).text == "2", "diff adds the new line");
    check(diff.at(3).kind == DiffLine::Kind::Same && diff.at(3).text == "three", "diff keeps the suffix");

    QTemporaryDir dir;
    check(dir.isValid(), "temporary directory");
    Vault vault;
    QString error;
    check(vault.createNew(dir.path(), "Field Notes", "Ada", &error), "create vault: " + error);

    bool existed = true;
    const QDate day(2024, 3, 2);
    const QString journal = vault.createJournal(day, &existed, &error);
    check(!journal.isEmpty() && !existed, "create a journal page: " + error);
    const QString journalAgain = vault.createJournal(day, &existed, &error);
    check(journalAgain == journal && existed, "opening today does not overwrite");

    const QString path = vault.createWrittenPage("Cities", false, &error);
    check(path == "notes/cities.md", "create a note: " + error);
    const QString first = textutil::toFileBytes("# Cities\n\nI want to live by the sea.");
    check(vault.recordVersion(path, first, "Began", &error), "record the beginning: " + error);
    const QString second = textutil::toFileBytes("# Cities\n\nI want to live by the sea.\n\nMountains, actually.");
    check(vault.recordVersion(path, second, "Changed my mind", &error), "record a later version: " + error);

    const QVector<GitRepository::Revision> history = vault.revisions(path, &error);
    check(history.size() == 2, "two versions on the page: " + error);
    if (history.size() < 2)
        return 1;
    check(history.back().authored.isValid(), "version dates parse");
    const QString oldest = vault.contentAt(history.back().hash, history.back().pathAtRevision, &error);
    check(oldest.contains("by the sea"), "the beginning is still there: " + error);
    check(!oldest.contains("Mountains"), "the beginning does not include the later thought");
    check(history.first().subject == "Changed my mind", "newest version keeps its line");

    const QString renamed = "notes/places.md";
    check(vault.recordRename(path, renamed, second, "Renamed to Places", &error), "rename keeps history: " + error);
    const QVector<GitRepository::Revision> followed = vault.revisions(renamed, &error);
    check(followed.size() == 3, "history follows the new name: " + error + " size=" + QString::number(followed.size()));
    if (followed.size() < 3)
        return 1;
    const QString stillThere = vault.contentAt(followed.back().hash, followed.back().pathAtRevision, &error);
    check(stillThere.contains("by the sea") && !stillThere.contains("Mountains"), "first thought survives the rename");

    check(vault.deletePage(renamed, "Deleted Places", &error), "delete the page: " + error);
    check(vault.pages(&error).size() == 1, "the journal page remains");

    check(vault.writeWorkingCopy("notes/Cities.md", "Hello\n", &error), "write a mixed-case page: " + error);
#ifdef Q_OS_WIN
    check(vault.uniquePath("notes/cities.md", "notes/Cities.md") == "notes/Cities.md", "case-only retitle keeps the file");
#else
    check(vault.uniquePath("notes/cities.md", "notes/Cities.md") == "notes/cities.md", "case-only retitle keeps the file");
#endif

    if (g_failures != 0) {
        std::cout << g_failures << " failed\n";
        return 1;
    }
    std::cout << "all passed\n";
    return 0;
}
