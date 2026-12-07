#include "GitRepository.h"
#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>
#include <QMessageBox>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("NoteGit");
    QApplication::setOrganizationName("NoteGit");
    QApplication::setApplicationDisplayName("NoteGit");
    QApplication::setStyle("Fusion");
    app.setFont(theme::interfaceFont(10));
    app.setStyleSheet(theme::stylesheet());
    const QIcon icon = theme::appIcon();
    app.setWindowIcon(icon);

    MainWindow window;
    window.setWindowIcon(icon);
    window.resize(1280, 820);
    window.show();

    if (GitRepository::gitProgram().isEmpty()) {
        QMessageBox::warning(&window, "Git is missing",
            "NoteGit needs Git to keep history. Install Git, then open a vault.");
    }
    return app.exec();
}
