#include "MainWindow.h"
#include "Vault.h"

#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <QWidget>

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

QPushButton* findButton(QWidget* root, const QString& text)
{
    for (QPushButton* button : root->findChildren<QPushButton*>()) {
        if (button->text() == text)
            return button;
    }
    return nullptr;
}

void acceptDialog(const QString& line, int whichLine)
{
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) {
        std::cout << "FAIL dialog did not open" << std::endl;
        ++g_failures;
        QApplication::exit(1);
        return;
    }
    const QList<QLineEdit*> edits = dialog->findChildren<QLineEdit*>();
    if (whichLine >= 0 && whichLine < edits.size() && !line.isNull())
        edits.at(whichLine)->setText(line);
    dialog->accept();
}

} // namespace

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    QApplication::setOrganizationName("NoteGitUiSmoke");
    QApplication::setApplicationName("NoteGitUiSmoke");
    QTemporaryDir configDir;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, configDir.path());

    QTemporaryDir vaultParent;
    check(vaultParent.isValid(), "temporary vault parent");

    QTimer::singleShot(40000, &app, [] { QApplication::exit(3); });

    MainWindow window;
    window.resize(1100, 720);
    window.show();

    QPushButton* newVault = findButton(&window, "New vault");
    check(newVault != nullptr, "welcome offers a new vault");
    if (!newVault)
        return 1;

    QTimer::singleShot(0, [&vaultParent] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) {
            std::cout << "FAIL new vault dialog" << std::endl;
            ++g_failures;
            QApplication::exit(1);
            return;
        }
        const QList<QLineEdit*> edits = dialog->findChildren<QLineEdit*>();
        if (edits.size() < 3) {
            std::cout << "FAIL vault fields" << std::endl;
            ++g_failures;
            QApplication::exit(1);
            return;
        }
        edits.at(0)->setText("Smoke");
        edits.at(1)->setText("Ada");
        edits.at(2)->setText(vaultParent.path());
        dialog->accept();
    });
    newVault->click();

    QPushButton* newNote = findButton(&window, "New note");
    check(newNote != nullptr, "new note is available");
    if (!newNote)
        return 1;
    QTimer::singleShot(0, [] { acceptDialog("Cities", 0); });
    newNote->click();

    auto* editor = window.findChild<QPlainTextEdit*>("editor");
    check(editor != nullptr, "editor is on the page");
    if (!editor)
        return 1;
    editor->setPlainText("I want to live by the sea.");
    QApplication::processEvents();

    QPushButton* record = findButton(&window, "Record version");
    check(record && record->isEnabled(), "the first version can be recorded");
    if (!record || !record->isEnabled())
        return 1;
    QTimer::singleShot(0, [] { acceptDialog("Began", 0); });
    record->click();

    editor->setPlainText("I want to live by the sea.\n\nMountains, actually.");
    QApplication::processEvents();
    check(record->isEnabled(), "a later change can be recorded");
    QTimer::singleShot(0, [] { acceptDialog("Changed my mind", 0); });
    record->click();
    check(!record->isEnabled(), "recorded pages wait for a new change");

    Vault vault;
    QString error;
    const QString root = QDir(vaultParent.path()).filePath("smoke");
    check(vault.openExisting(root, "Ada", &error), "vault opened after writing: " + error);
    const QVector<GitRepository::Revision> history = vault.revisions("notes/cities.md", &error);
    check(history.size() == 2, "the page has two recorded versions");
    if (history.size() >= 2) {
        const QString oldest = vault.contentAt(history.back().hash, history.back().pathAtRevision, &error);
        check(oldest.contains("by the sea") && !oldest.contains("Mountains"), "the beginning is still the first thought");
        check(history.first().subject == "Changed my mind", "the newest line is the later thought");
    }

    QPushButton* fromStart = findButton(&window, "From the beginning");
    check(fromStart && fromStart->isEnabled(), "from the beginning is available");
    if (fromStart)
        fromStart->click();
    bool chronicleVisible = false;
    for (QWidget* widget : window.findChildren<QWidget*>()) {
        if (widget->metaObject()->className() == QByteArray("ChronicleView") && widget->isVisible())
            chronicleVisible = true;
    }
    check(chronicleVisible, "from the beginning shows the trail");

    if (g_failures != 0) {
        std::cout << g_failures << " failed" << std::endl;
        return 1;
    }
    std::cout << "all passed" << std::endl;
    return 0;
}
