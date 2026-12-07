#pragma once

#include "Vault.h"

#include <QMainWindow>
#include <QVector>

class ChronicleView;
class HistoryView;
class QAction;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTextBrowser;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;

struct CachedRevision {
    GitRepository::Revision revision;
    QString canonical;
    int words = 0;
    bool readable = true;
};

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void buildUi();
    void buildMenus();
    QWidget* buildSidebar();
    QWidget* buildSheet();
    QWidget* buildHistoryColumn();
    void newVault();
    void openFolder();
    void adoptVault();
    void setVaultChrome(bool open);
    void setPageChrome(bool open);
    void rememberVault();
    void showEmptyPage();
    bool loadPage(const QString& relativePath);
    bool flushWorkingCopy();
    void selectTreePath(const QString& path);
    void scheduleSave();
    void rebuildTree();
    void rebuildHistory();
    void refreshDirtyState();
    void recordCurrent();
    void showEditor();
    void showRevision(const QString& id);
    void showChanges(bool changes);
    void showChronicle();
    void leaveOverlay();
    void deleteCurrent();
    void createToday();
    void createNote(bool textFile);
    void createJournalForDate();
    void revealCurrentFolder();
    void onTreeChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous);
    void onTitleFinished();
    void updateCurrentItemTitle();
    void updateWindowTitle();
    void showError(const QString& message);
    QString composeLogical() const;
    QString composeFile() const;
    QString currentTitle() const;
    QString desiredPath() const;
    bool dirty() const;
    bool journalOpen() const;

    Vault m_vault;
    QString m_author;
    QString m_currentPath;
    QString m_loadedTitle;
    QString m_headCanonical;
    QString m_diskCanonical;
    QString m_readingHash;
    bool m_heading = false;
    bool m_blankAfterHeading = true;
    bool m_tracked = false;
    bool m_loading = false;
    bool m_rebuildingTree = false;
    QVector<CachedRevision> m_revisions;

    QTreeWidget* m_tree = nullptr;
    QLineEdit* m_search = nullptr;
    QLabel* m_vaultTitle = nullptr;
    QLabel* m_footer = nullptr;
    QPushButton* m_todayButton = nullptr;
    QPushButton* m_noteButton = nullptr;
    QLabel* m_kicker = nullptr;
    QLineEdit* m_title = nullptr;
    QPlainTextEdit* m_editor = nullptr;
    QLabel* m_status = nullptr;
    QPushButton* m_record = nullptr;
    QPushButton* m_fromBeginning = nullptr;
    QLabel* m_readBanner = nullptr;
    QPlainTextEdit* m_reader = nullptr;
    QTextBrowser* m_diff = nullptr;
    QPushButton* m_modeVersion = nullptr;
    QPushButton* m_modeChanges = nullptr;
    QStackedWidget* m_rootStack = nullptr;
    QStackedWidget* m_sheetStack = nullptr;
    QStackedWidget* m_readStack = nullptr;
    HistoryView* m_history = nullptr;
    QLabel* m_historyNote = nullptr;
    ChronicleView* m_chronicle = nullptr;
    QTimer* m_saveTimer = nullptr;
    QTimer* m_searchTimer = nullptr;
    QAction* m_todayAction = nullptr;
    QAction* m_noteAction = nullptr;
    QAction* m_textAction = nullptr;
    QAction* m_dateAction = nullptr;
    QAction* m_recordAction = nullptr;
    QAction* m_chronicleAction = nullptr;
    QAction* m_deleteAction = nullptr;
    QAction* m_folderAction = nullptr;
};
