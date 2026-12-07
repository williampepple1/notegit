#include "MainWindow.h"

#include "ChronicleView.h"
#include "Diff.h"
#include "HistoryView.h"
#include "TextUtil.h"
#include "Theme.h"

#include <QButtonGroup>
#include <QCloseEvent>
#include <QDateEdit>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFrame>
#include <QHash>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <optional>

namespace {

constexpr int PathRole = Qt::UserRole;

QString wordLabel(int words)
{
    if (words <= 0)
        return QStringLiteral("No words yet");
    if (words == 1)
        return QStringLiteral("1 word");
    return QString("%1 words").arg(words);
}

QString formatWhen(const QDateTime& authored)
{
    const QDateTime local = authored.toLocalTime();
    const QDate date = local.date();
    QString day;
    if (!date.isValid())
        day = QStringLiteral("Undated");
    else if (date == QDate::currentDate())
        day = QStringLiteral("Today");
    else if (date == QDate::currentDate().addDays(-1))
        day = QStringLiteral("Yesterday");
    else
        day = QLocale::system().toString(date, "d MMMM yyyy");
    if (!local.isValid())
        return day;
    return day + QStringLiteral(" · ") + local.toString("HH:mm");
}

QTreeWidgetItem* findPageItem(QTreeWidgetItem* item, const QString& path)
{
    if (!item)
        return nullptr;
    if (item->data(0, PathRole).toString() == path)
        return item;
    for (int i = 0; i < item->childCount(); ++i) {
        if (QTreeWidgetItem* found = findPageItem(item->child(i), path))
            return found;
    }
    return nullptr;
}

std::optional<QString> askRecordMessage(QWidget* parent, bool first)
{
    QDialog dialog(parent);
    dialog.setWindowTitle("Record a version");
    auto* layout = new QVBoxLayout(&dialog);
    auto* explain = new QLabel("Write a line you will understand later. It is what you will see in the history.", &dialog);
    explain->setWordWrap(true);
    auto* edit = new QLineEdit(&dialog);
    if (first) {
        edit->setText("Started");
        edit->selectAll();
    } else {
        edit->setPlaceholderText("What changed?");
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Record version");
    buttons->button(QDialogButtonBox::Cancel)->setObjectName("quiet");
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(explain);
    layout->addWidget(edit);
    layout->addWidget(buttons);
    dialog.resize(460, 170);
    edit->setFocus();
    if (dialog.exec() != QDialog::Accepted)
        return std::nullopt;
    return edit->text();
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    buildUi();
    buildMenus();

    QSettings settings;
    m_author = settings.value("authorName").toString();
    const QString last = settings.value("lastVault").toString();
    bool opened = false;
    if (!last.isEmpty() && Vault::looksLikeRepository(last)) {
        QString error;
        opened = m_vault.openExisting(last, m_author, &error);
    }
    if (opened)
        adoptVault();
    else
        setVaultChrome(false);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (!flushWorkingCopy()) {
        event->ignore();
        return;
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::buildUi()
{
    m_rootStack = new QStackedWidget(this);
    setCentralWidget(m_rootStack);

    auto* welcome = new QWidget(this);
    welcome->setObjectName("board");
    auto* welcomeLayout = new QVBoxLayout(welcome);
    welcomeLayout->setContentsMargins(64, 48, 64, 48);
    welcomeLayout->setSpacing(14);
    auto* welcomeTitle = new QLabel("NoteGit", welcome);
    welcomeTitle->setFont(theme::writingFont(36));
    auto* welcomeCopy = new QLabel(
        "A page can change. Earlier versions stay, so you can read what you thought from the beginning.", welcome);
    welcomeCopy->setWordWrap(true);
    welcomeCopy->setFont(theme::writingFont(14));
    welcomeCopy->setMaximumWidth(560);
    auto* welcomeRow = new QHBoxLayout;
    auto* welcomeNew = new QPushButton("New vault", welcome);
    auto* welcomeOpen = new QPushButton("Open a folder", welcome);
    welcomeOpen->setObjectName("quiet");
    welcomeRow->addWidget(welcomeNew);
    welcomeRow->addWidget(welcomeOpen);
    welcomeRow->addStretch();
    welcomeLayout->addStretch();
    welcomeLayout->addWidget(welcomeTitle);
    welcomeLayout->addWidget(welcomeCopy);
    welcomeLayout->addLayout(welcomeRow);
    welcomeLayout->addStretch();
    connect(welcomeNew, &QPushButton::clicked, this, &MainWindow::newVault);
    connect(welcomeOpen, &QPushButton::clicked, this, &MainWindow::openFolder);

    auto* work = new QSplitter(Qt::Horizontal, this);
    work->setObjectName("board");
    work->addWidget(buildSidebar());
    work->addWidget(buildSheet());
    work->addWidget(buildHistoryColumn());
    work->setStretchFactor(0, 0);
    work->setStretchFactor(1, 1);
    work->setStretchFactor(2, 0);
    work->setCollapsible(0, false);
    work->setCollapsible(1, false);
    work->setCollapsible(2, false);
    work->setSizes({280, 760, 320});

    m_chronicle = new ChronicleView(this);
    connect(m_chronicle, &ChronicleView::backRequested, this, &MainWindow::leaveOverlay);

    m_rootStack->addWidget(welcome);
    m_rootStack->addWidget(work);
    m_rootStack->addWidget(m_chronicle);

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    connect(m_saveTimer, &QTimer::timeout, this, &MainWindow::flushWorkingCopy);
    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    connect(m_searchTimer, &QTimer::timeout, this, &MainWindow::rebuildTree);

    connect(m_editor, &QPlainTextEdit::textChanged, this, &MainWindow::scheduleSave);
    connect(m_title, &QLineEdit::textChanged, this, &MainWindow::scheduleSave);
    connect(m_title, &QLineEdit::editingFinished, this, &MainWindow::onTitleFinished);
    connect(m_title, &QLineEdit::returnPressed, this, [this] { m_editor->setFocus(); });
    connect(m_search, &QLineEdit::textChanged, this, [this] { m_searchTimer->start(200); });
    connect(m_tree, &QTreeWidget::currentItemChanged, this, &MainWindow::onTreeChanged);
    connect(m_history, &HistoryView::entryActivated, this, &MainWindow::showRevision);
    connect(m_record, &QPushButton::clicked, this, &MainWindow::recordCurrent);
    connect(m_fromBeginning, &QPushButton::clicked, this, &MainWindow::showChronicle);
    connect(m_todayButton, &QPushButton::clicked, this, &MainWindow::createToday);
    connect(m_noteButton, &QPushButton::clicked, this, [this] { createNote(false); });
    connect(m_modeVersion, &QPushButton::toggled, this, [this](bool on) {
        if (on)
            showChanges(false);
    });
    connect(m_modeChanges, &QPushButton::toggled, this, [this](bool on) {
        if (on)
            showChanges(true);
    });

    m_tree->viewport()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree->viewport(), &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QTreeWidgetItem* item = m_tree->itemAt(pos);
        if (!item)
            return;
        const QString path = item->data(0, PathRole).toString();
        if (path.isEmpty())
            return;
        QMenu menu;
        menu.addAction("Open", this, [this, path] {
            if (!flushWorkingCopy())
                return;
            if (loadPage(path))
                selectTreePath(path);
        });
        menu.addAction("Delete", this, [this, path] {
            if (path != m_currentPath) {
                if (!flushWorkingCopy() || !loadPage(path))
                    return;
                selectTreePath(path);
            }
            deleteCurrent();
        });
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
    });

    auto* find = new QShortcut(QKeySequence::Find, this);
    connect(find, &QShortcut::activated, this, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(escape, &QShortcut::activated, this, &MainWindow::leaveOverlay);
}

void MainWindow::buildMenus()
{
    auto* vaultMenu = menuBar()->addMenu("Vault");
    vaultMenu->addAction("New vault…", this, &MainWindow::newVault);
    vaultMenu->addAction("Open folder…", QKeySequence::Open, this, &MainWindow::openFolder);

    auto* pageMenu = menuBar()->addMenu("Page");
    m_todayAction = pageMenu->addAction("Today's journal", QKeySequence(Qt::CTRL | Qt::Key_J), this, &MainWindow::createToday);
    m_noteAction = pageMenu->addAction("New note…", QKeySequence::New, this, [this] { createNote(false); });
    m_textAction = pageMenu->addAction("New text file…", this, [this] { createNote(true); });
    m_dateAction = pageMenu->addAction("Journal page for a date…", this, &MainWindow::createJournalForDate);
    pageMenu->addSeparator();
    m_recordAction = pageMenu->addAction("Record version", QKeySequence::Save, this, &MainWindow::recordCurrent);
    m_chronicleAction = pageMenu->addAction("From the beginning", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H), this, &MainWindow::showChronicle);
    m_deleteAction = pageMenu->addAction("Delete page", this, &MainWindow::deleteCurrent);
    m_folderAction = pageMenu->addAction("Show in folder", this, &MainWindow::revealCurrentFolder);

    auto* helpMenu = menuBar()->addMenu("Help");
    helpMenu->addAction("About NoteGit", this, [this] {
        QMessageBox::about(this, "About NoteGit",
            "NoteGit keeps every recorded version of a page, so you can read what you thought from the beginning.\n\n"
            "Pages are text files in a folder. History is git.");
    });
}

QWidget* MainWindow::buildSidebar()
{
    auto* sidebar = new QWidget(this);
    sidebar->setObjectName("sidebar");
    sidebar->setMinimumWidth(230);
    auto* layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(16, 18, 16, 14);
    layout->setSpacing(10);

    auto* brandRow = new QHBoxLayout;
    auto* mark = new QLabel(sidebar);
    const qreal dpr = mark->devicePixelRatioF();
    QPixmap markPixmap = theme::appIcon().pixmap(qRound(28 * dpr), qRound(28 * dpr));
    markPixmap.setDevicePixelRatio(dpr);
    mark->setPixmap(markPixmap);
    auto* brand = new QLabel("NoteGit", sidebar);
    brand->setObjectName("brand");
    brand->setFont(theme::interfaceFont(16));
    brandRow->addWidget(mark);
    brandRow->addWidget(brand);
    brandRow->addStretch();

    m_vaultTitle = new QLabel("No vault open", sidebar);
    m_vaultTitle->setObjectName("vaultName");
    m_vaultTitle->setWordWrap(true);
    m_vaultTitle->setFont(theme::interfaceFont(9));

    auto* actions = new QHBoxLayout;
    m_todayButton = new QPushButton("Today", sidebar);
    m_noteButton = new QPushButton("New note", sidebar);
    m_todayButton->setToolTip("Open today's journal (Ctrl+J)");
    m_noteButton->setToolTip("New note (Ctrl+N)");
    actions->addWidget(m_todayButton);
    actions->addWidget(m_noteButton);

    m_search = new QLineEdit(sidebar);
    m_search->setPlaceholderText("Find a page");
    m_search->setClearButtonEnabled(true);

    m_tree = new QTreeWidget(sidebar);
    m_tree->setHeaderHidden(true);
    m_tree->setIndentation(16);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);

    m_footer = new QLabel("History is stored with git in this folder.", sidebar);
    m_footer->setObjectName("footer");
    m_footer->setWordWrap(true);
    m_footer->setFont(theme::interfaceFont(8));

    layout->addLayout(brandRow);
    layout->addWidget(m_vaultTitle);
    layout->addLayout(actions);
    layout->addWidget(m_search);
    layout->addWidget(m_tree, 1);
    layout->addWidget(m_footer);
    return sidebar;
}

QWidget* MainWindow::buildSheet()
{
    auto* sheet = new QWidget(this);
    sheet->setObjectName("sheet");
    sheet->setMinimumWidth(420);
    m_sheetStack = new QStackedWidget(sheet);

    auto* editorPage = new QWidget(sheet);
    auto* editorLayout = new QVBoxLayout(editorPage);
    editorLayout->setContentsMargins(28, 18, 28, 16);
    editorLayout->setSpacing(8);
    m_kicker = new QLabel(editorPage);
    m_kicker->setObjectName("kicker");
    m_kicker->setFont(theme::interfaceFont(9));
    m_title = new QLineEdit(editorPage);
    m_title->setObjectName("title");
    m_title->setPlaceholderText("Title");
    m_title->setFont(theme::writingFont(22));
    m_editor = new QPlainTextEdit(editorPage);
    m_editor->setObjectName("editor");
    m_editor->setPlaceholderText("What do you think?");
    m_editor->setFont(theme::writingFont(14));
    m_editor->setTabStopDistance(28);
    m_editor->document()->setDocumentMargin(2);
    m_editor->setAccessibleName("Page");
    auto* statusRow = new QHBoxLayout;
    m_status = new QLabel(editorPage);
    m_status->setObjectName("quiet");
    m_status->setFont(theme::interfaceFont(9));
    m_record = new QPushButton("Record version", editorPage);
    m_record->setToolTip("Keep this version (Ctrl+S)");
    statusRow->addWidget(m_status);
    statusRow->addStretch();
    statusRow->addWidget(m_record);
    editorLayout->addWidget(m_kicker);
    editorLayout->addWidget(m_title);
    editorLayout->addWidget(m_editor, 1);
    editorLayout->addLayout(statusRow);

    auto* readerPage = new QWidget(sheet);
    auto* readerLayout = new QVBoxLayout(readerPage);
    readerLayout->setContentsMargins(28, 18, 28, 16);
    readerLayout->setSpacing(8);
    m_readBanner = new QLabel(readerPage);
    m_readBanner->setWordWrap(true);
    m_readBanner->setFont(theme::interfaceFont(11));
    auto* hint = new QLabel("You are reading a past version.", readerPage);
    hint->setObjectName("kicker");
    hint->setFont(theme::interfaceFont(9));
    auto* modeRow = new QHBoxLayout;
    m_modeVersion = new QPushButton("This version", readerPage);
    m_modeChanges = new QPushButton("Changes", readerPage);
    m_modeVersion->setObjectName("segment");
    m_modeChanges->setObjectName("segment");
    m_modeVersion->setCheckable(true);
    m_modeChanges->setCheckable(true);
    m_modeVersion->setChecked(true);
    auto* modes = new QButtonGroup(readerPage);
    modes->setExclusive(true);
    modes->addButton(m_modeVersion);
    modes->addButton(m_modeChanges);
    auto* returnCurrent = new QPushButton("Return to current", readerPage);
    returnCurrent->setObjectName("quiet");
    connect(returnCurrent, &QPushButton::clicked, this, &MainWindow::showEditor);
    modeRow->addWidget(m_modeVersion);
    modeRow->addWidget(m_modeChanges);
    modeRow->addStretch();
    modeRow->addWidget(returnCurrent);
    m_readStack = new QStackedWidget(readerPage);
    m_reader = new QPlainTextEdit(readerPage);
    m_reader->setObjectName("reader");
    m_reader->setReadOnly(true);
    m_reader->setFont(theme::writingFont(14));
    m_reader->document()->setDocumentMargin(2);
    m_diff = new QTextBrowser(readerPage);
    m_diff->setObjectName("diffView");
    m_diff->setOpenExternalLinks(false);
    m_readStack->addWidget(m_reader);
    m_readStack->addWidget(m_diff);
    readerLayout->addWidget(m_readBanner);
    readerLayout->addWidget(hint);
    readerLayout->addLayout(modeRow);
    readerLayout->addWidget(m_readStack, 1);

    auto* emptyPage = new QWidget(sheet);
    emptyPage->setObjectName("sheet");
    auto* emptyLayout = new QVBoxLayout(emptyPage);
    auto* emptyLabel = new QLabel("Choose a page, or start one.", emptyPage);
    emptyLabel->setFont(theme::writingFont(18));
    emptyLabel->setAlignment(Qt::AlignCenter);
    emptyLayout->addStretch();
    emptyLayout->addWidget(emptyLabel);
    emptyLayout->addStretch();

    m_sheetStack->addWidget(editorPage);
    m_sheetStack->addWidget(readerPage);
    m_sheetStack->addWidget(emptyPage);
    m_sheetStack->setCurrentIndex(2);

    auto* layout = new QVBoxLayout(sheet);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_sheetStack);
    return sheet;
}

QWidget* MainWindow::buildHistoryColumn()
{
    auto* column = new QWidget(this);
    column->setObjectName("board");
    column->setMinimumWidth(260);
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(16, 18, 14, 14);
    layout->setSpacing(8);
    auto* heading = new QLabel("History", column);
    heading->setFont(theme::interfaceFont(14));
    auto* hint = new QLabel("Newest on top. Taller bands changed more.", column);
    hint->setObjectName("quiet");
    hint->setWordWrap(true);
    hint->setFont(theme::interfaceFont(8));
    m_historyNote = new QLabel(column);
    m_historyNote->setObjectName("quiet");
    m_historyNote->setWordWrap(true);
    m_historyNote->setFont(theme::interfaceFont(8));
    m_historyNote->hide();
    m_fromBeginning = new QPushButton("From the beginning", column);
    m_fromBeginning->setObjectName("quiet");
    m_fromBeginning->setToolTip("Read every version, oldest first (Ctrl+Shift+H)");
    m_history = new HistoryView(column);
    layout->addWidget(heading);
    layout->addWidget(hint);
    layout->addWidget(m_historyNote);
    layout->addWidget(m_fromBeginning);
    layout->addWidget(m_history, 1);
    return column;
}

void MainWindow::newVault()
{
    QDialog dialog(this);
    dialog.setWindowTitle("New vault");
    auto* name = new QLineEdit("Notes", &dialog);
    auto* author = new QLineEdit(m_author, &dialog);
    author->setPlaceholderText("Your name");
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    auto* location = new QLineEdit(QDir(documents).filePath("NoteGit"), &dialog);
    auto* browse = new QPushButton("Browse", &dialog);
    browse->setObjectName("quiet");
    connect(browse, &QPushButton::clicked, &dialog, [location, &dialog] {
        const QString picked = QFileDialog::getExistingDirectory(&dialog, "Location", location->text());
        if (!picked.isEmpty())
            location->setText(picked);
    });
    auto* locationRow = new QWidget(&dialog);
    auto* locationLayout = new QHBoxLayout(locationRow);
    locationLayout->setContentsMargins(0, 0, 0, 0);
    locationLayout->addWidget(location, 1);
    locationLayout->addWidget(browse);
    auto* form = new QFormLayout;
    form->addRow("Vault name", name);
    form->addRow("Your name", author);
    form->addRow("Location", locationRow);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Create vault");
    buttons->button(QDialogButtonBox::Cancel)->setObjectName("quiet");
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto* layout = new QVBoxLayout(&dialog);
    auto* explain = new QLabel("A vault is a folder. Each page is a text file, and every recorded version stays in that folder.", &dialog);
    explain->setWordWrap(true);
    layout->addWidget(explain);
    layout->addLayout(form);
    layout->addWidget(buttons);
    dialog.resize(480, 230);
    if (dialog.exec() != QDialog::Accepted)
        return;

    if (!flushWorkingCopy())
        return;

    const QString who = author->text().trimmed().isEmpty() ? QString("NoteGit") : author->text().trimmed();
    QString error;
    if (!m_vault.createNew(location->text().trimmed(), name->text().trimmed(), who, &error)) {
        showError(error);
        return;
    }
    m_author = who;
    adoptVault();
}

void MainWindow::openFolder()
{
    const QString start = m_vault.isOpen()
        ? m_vault.root()
        : QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString directory = QFileDialog::getExistingDirectory(this, "Open a folder", start);
    if (directory.isEmpty())
        return;

    if (!flushWorkingCopy())
        return;
    QString error;
    if (Vault::looksLikeRepository(directory)) {
        const bool marker = QFileInfo::exists(QDir(directory).filePath(".notegit.json"));
        if (!marker) {
            const auto answer = QMessageBox::question(this, "Open this folder",
                "This folder already keeps history with git. Recording a version writes a commit in that history.");
            if (answer != QMessageBox::Yes)
                return;
        }
        if (!m_vault.openExisting(directory, m_author, &error)) {
            showError(error);
            return;
        }
    } else {
        const auto answer = QMessageBox::question(this, "Start history",
            "Start keeping history in this folder? Text files already here become the first version.");
        if (answer != QMessageBox::Yes)
            return;
        const QString who = m_author.trimmed().isEmpty() ? QString("NoteGit") : m_author.trimmed();
        if (!m_vault.startHistory(directory, QFileInfo(directory).fileName(), who, &error)) {
            showError(error);
            return;
        }
        m_author = who;
    }
    adoptVault();
}

void MainWindow::adoptVault()
{
    rememberVault();
    {
        const QSignalBlocker blocker(m_search);
        m_search->clear();
    }
    m_todayButton->setVisible(true);
    m_noteButton->setVisible(true);
    m_search->setVisible(true);
    m_tree->setVisible(true);
    m_footer->setVisible(true);
    m_vaultTitle->setText(m_vault.name());
    m_todayAction->setEnabled(true);
    m_noteAction->setEnabled(true);
    m_textAction->setEnabled(true);
    m_dateAction->setEnabled(true);
    m_rootStack->setCurrentIndex(1);
    showEmptyPage();
    rebuildTree();
    updateWindowTitle();
}

void MainWindow::setVaultChrome(bool open)
{
    m_todayButton->setVisible(open);
    m_noteButton->setVisible(open);
    m_search->setVisible(open);
    m_tree->setVisible(open);
    m_footer->setVisible(open);
    m_vaultTitle->setText(open ? m_vault.name() : QString("No vault open"));
    m_todayAction->setEnabled(open);
    m_noteAction->setEnabled(open);
    m_textAction->setEnabled(open);
    m_dateAction->setEnabled(open);
    if (!open) {
        m_rootStack->setCurrentIndex(0);
        showEmptyPage();
    }
}

void MainWindow::setPageChrome(bool open)
{
    m_chronicleAction->setEnabled(open);
    m_deleteAction->setEnabled(open);
    m_folderAction->setEnabled(open);
    m_fromBeginning->setEnabled(open);
    m_title->setReadOnly(!open || journalOpen());
    if (!open) {
        m_record->setEnabled(false);
        m_recordAction->setEnabled(false);
    }
}

void MainWindow::rememberVault()
{
    QSettings settings;
    settings.setValue("lastVault", m_vault.root());
    settings.setValue("authorName", m_author);
}

void MainWindow::showEmptyPage()
{
    m_saveTimer->stop();
    m_loading = true;
    m_currentPath.clear();
    m_readingHash.clear();
    m_loadedTitle.clear();
    m_headCanonical.clear();
    m_diskCanonical.clear();
    m_heading = false;
    m_blankAfterHeading = true;
    m_tracked = false;
    m_revisions.clear();
    m_title->clear();
    m_editor->clear();
    m_kicker->clear();
    m_loading = false;
    m_sheetStack->setCurrentIndex(2);
    m_history->setSelectedId({});
    m_history->setRecorded({});
    m_history->setWorking(false, {});
    if (m_historyNote)
        m_historyNote->hide();
    setPageChrome(false);
    refreshDirtyState();
    updateWindowTitle();
}

bool MainWindow::loadPage(const QString& relativePath)
{
    QString error;
    const QString disk = m_vault.readWorkingCopy(relativePath, &error);
    if (!error.isEmpty()) {
        showError(error);
        return false;
    }
    QDate journalDate;
    const bool journal = textutil::journalDateFromPath(relativePath, &journalDate);
    const QString fallback = journal
        ? QLocale::system().toString(journalDate, "d MMMM yyyy")
        : textutil::humanizeStem(QFileInfo(relativePath).completeBaseName());
    const textutil::ParsedPage parsed = textutil::parsePage(disk, fallback);

    QString head;
    bool tracked = false;
    QString headError;
    if (!m_vault.headContent(relativePath, &head, &tracked, &headError)) {
        showError(headError);
        return false;
    }

    m_loading = true;
    m_currentPath = relativePath;
    m_heading = parsed.heading;
    m_blankAfterHeading = parsed.blankAfterHeading;
    m_tracked = tracked;
    m_headCanonical = textutil::canonical(head);
    m_diskCanonical = textutil::canonical(disk);
    m_loadedTitle = parsed.title;
    m_title->setText(m_loadedTitle);
    m_editor->setPlainText(parsed.body);
    m_editor->setPlaceholderText(journal ? "What belongs on this day?" : "What do you think?");
    if (journal)
        m_kicker->setText("Journal · " + QLocale::system().toString(journalDate, "dddd"));
    else if (QFileInfo(relativePath).suffix().compare("txt", Qt::CaseInsensitive) == 0
        || QFileInfo(relativePath).suffix().compare("text", Qt::CaseInsensitive) == 0)
        m_kicker->setText("Text");
    else
        m_kicker->setText("Note");
    m_loading = false;

    if (m_rootStack->currentIndex() != 1)
        m_rootStack->setCurrentIndex(1);
    m_sheetStack->setCurrentIndex(0);
    setPageChrome(true);
    showEditor();
    rebuildHistory();
    updateCurrentItemTitle();
    updateWindowTitle();
    m_editor->setFocus();
    return true;
}

bool MainWindow::flushWorkingCopy()
{
    if (m_loading || m_currentPath.isEmpty() || !m_vault.isOpen())
        return true;
    const QString logical = composeLogical();
    if (logical == m_diskCanonical)
        return true;
    QString error;
    if (!m_vault.writeWorkingCopy(m_currentPath, composeFile(), &error)) {
        showError(error);
        return false;
    }
    m_diskCanonical = logical;
    return true;
}

void MainWindow::selectTreePath(const QString& path)
{
    m_rebuildingTree = true;
    m_tree->setCurrentItem(findPageItem(m_tree->invisibleRootItem(), path));
    m_rebuildingTree = false;
}

void MainWindow::scheduleSave()
{
    if (m_loading || m_currentPath.isEmpty())
        return;
    m_saveTimer->start(400);
    refreshDirtyState();
    updateWindowTitle();
}

void MainWindow::rebuildTree()
{
    m_rebuildingTree = true;
    m_tree->clear();
    if (!m_vault.isOpen()) {
        m_rebuildingTree = false;
        return;
    }

    const QString filter = m_search->text().trimmed();
    QString error;
    const QVector<Vault::Page> pages = m_vault.pages(&error);
    QVector<Vault::Page> journals;
    QVector<Vault::Page> writings;
    for (const Vault::Page& page : pages) {
        if (!filter.isEmpty()) {
            const QString content = m_vault.readWorkingCopy(page.relativePath, &error);
            const bool match = page.title.contains(filter, Qt::CaseInsensitive)
                || page.relativePath.contains(filter, Qt::CaseInsensitive)
                || content.contains(filter, Qt::CaseInsensitive);
            if (!match)
                continue;
        }
        if (page.kind == Vault::PageKind::Journal)
            journals.push_back(page);
        else
            writings.push_back(page);
    }
    std::sort(journals.begin(), journals.end(), [](const Vault::Page& a, const Vault::Page& b) {
        if (a.journalDate != b.journalDate)
            return a.journalDate > b.journalDate;
        return a.relativePath < b.relativePath;
    });
    std::sort(writings.begin(), writings.end(), [](const Vault::Page& a, const Vault::Page& b) {
        return a.relativePath.localeAwareCompare(b.relativePath) < 0;
    });

    auto addSection = [](QTreeWidget* tree, const QString& title) {
        auto* item = new QTreeWidgetItem(tree, {title});
        item->setFlags(Qt::ItemIsEnabled);
        QFont font = item->font(0);
        font.setBold(true);
        item->setFont(0, font);
        return item;
    };
    QTreeWidgetItem* journalRoot = addSection(m_tree, "Journal");
    QTreeWidgetItem* notesRoot = addSection(m_tree, "Notes");

    if (journals.isEmpty()) {
        auto* none = new QTreeWidgetItem(journalRoot, {filter.isEmpty() ? "No journal pages" : "No matches"});
        none->setFlags(Qt::NoItemFlags);
    }
    for (const Vault::Page& page : journals) {
        auto* item = new QTreeWidgetItem(journalRoot, {page.title});
        item->setData(0, PathRole, page.relativePath);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    }

    if (writings.isEmpty()) {
        auto* none = new QTreeWidgetItem(notesRoot, {filter.isEmpty() ? "No notes" : "No matches"});
        none->setFlags(Qt::NoItemFlags);
    }
    QHash<QString, QTreeWidgetItem*> folders;
    folders.insert(QString(), notesRoot);
    for (const Vault::Page& page : writings) {
        QString display = page.relativePath;
        if (display.startsWith("notes/"))
            display.remove(0, 6);
        QStringList parts = display.split('/');
        parts.removeLast();
        QTreeWidgetItem* parent = notesRoot;
        QString key;
        for (const QString& folder : parts) {
            key = key.isEmpty() ? folder : key + "/" + folder;
            if (!folders.contains(key)) {
                auto* node = new QTreeWidgetItem(parent, {folder});
                node->setFlags(Qt::ItemIsEnabled);
                folders.insert(key, node);
            }
            parent = folders.value(key);
        }
        auto* item = new QTreeWidgetItem(parent, {page.title});
        item->setData(0, PathRole, page.relativePath);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    }

    m_tree->expandAll();
    if (!m_currentPath.isEmpty()) {
        if (QTreeWidgetItem* current = findPageItem(m_tree->invisibleRootItem(), m_currentPath))
            m_tree->setCurrentItem(current);
    }
    m_rebuildingTree = false;
}

void MainWindow::rebuildHistory()
{
    m_revisions.clear();
    if (m_currentPath.isEmpty() || !m_vault.isOpen()) {
        m_history->setRecorded({});
        if (m_historyNote)
            m_historyNote->hide();
        refreshDirtyState();
        return;
    }

    QString error;
    const QVector<GitRepository::Revision> revisions = m_vault.revisions(m_currentPath, &error);
    if (!error.isEmpty())
        showError(error);
    bool warnedUnread = false;
    for (const GitRepository::Revision& revision : revisions) {
        QString readError;
        const QString content = m_vault.contentAt(revision.hash, revision.pathAtRevision, &readError);
        CachedRevision cached;
        cached.revision = revision;
        cached.readable = readError.isEmpty();
        if (!cached.readable && !warnedUnread) {
            showError(readError);
            warnedUnread = true;
        }
        cached.canonical = cached.readable ? textutil::canonical(content) : QString();
        cached.words = cached.readable
            ? textutil::wordCount(textutil::proseText(cached.canonical, currentTitle()))
            : 0;
        m_revisions.push_back(cached);
    }

    const int count = m_revisions.size();
    QVector<HistoryEntry> entries;
    entries.reserve(count);
    for (int i = 0; i < count; ++i) {
        const bool beginning = i == count - 1;
        const CachedRevision& cached = m_revisions.at(i);
        const int olderWords = beginning ? 0 : m_revisions.at(i + 1).words;
        const bool changed = cached.readable && (beginning || cached.canonical != m_revisions.at(i + 1).canonical);
        HistoryEntry entry;
        entry.id = cached.revision.hash;
        entry.when = formatWhen(cached.revision.authored);
        entry.subject = cached.revision.subject.isEmpty() ? QString("Updated") : cached.revision.subject;
        entry.meta = cached.readable ? wordLabel(cached.words) : QString("Could not read this version");
        entry.magnitude = cached.readable
            ? textutil::changeMagnitude(cached.words, olderWords, beginning, changed)
            : 0;
        entry.band = theme::band(count - 1 - i);
        entries.push_back(entry);
    }
    m_history->setRecorded(entries);
    if (m_historyNote) {
        const bool truncated = count >= GitRepository::historyLimit;
        m_historyNote->setVisible(truncated);
        if (truncated)
            m_historyNote->setText(QString("This list shows the latest %1 versions. Older ones stay in the folder.")
                .arg(GitRepository::historyLimit));
    }
    if (!m_readingHash.isEmpty())
        m_history->setSelectedId(m_readingHash);
    refreshDirtyState();
}

void MainWindow::refreshDirtyState()
{
    const bool page = !m_currentPath.isEmpty();
    const bool unrecorded = page && dirty();
    const int words = page ? textutil::wordCount(m_editor->toPlainText()) : 0;
    if (!page)
        m_status->clear();
    else
        m_status->setText(wordLabel(words) + (unrecorded ? QStringLiteral(" · not recorded") : QStringLiteral(" · recorded")));
    const bool canRecord = unrecorded && m_readingHash.isEmpty() && m_rootStack->currentIndex() != 2;
    m_record->setEnabled(canRecord);
    if (m_recordAction)
        m_recordAction->setEnabled(canRecord);
    if (m_history)
        m_history->setWorking(unrecorded, wordLabel(words));
}

void MainWindow::recordCurrent()
{
    if (m_currentPath.isEmpty() || !m_vault.isOpen())
        return;
    onTitleFinished();
    if (!dirty())
        return;
    const auto message = askRecordMessage(this, !m_tracked);
    if (!message.has_value())
        return;
    QString text = message->trimmed();
    if (text.isEmpty())
        text = m_tracked ? QString("Updated") : QString("Started");

    m_saveTimer->stop();
    const QString dest = desiredPath();
    const QString file = composeFile();
    const bool moved = dest != m_currentPath;
    QString error;
    const bool ok = moved
        ? m_vault.recordRename(m_currentPath, dest, file, text, &error)
        : m_vault.recordVersion(m_currentPath, file, text, &error);
    if (moved && QFileInfo::exists(QDir(m_vault.root()).filePath(dest)))
        m_currentPath = dest;
    if (!ok) {
        showError(error);
        rebuildTree();
        rebuildHistory();
        return;
    }
    m_tracked = true;
    m_headCanonical = composeLogical();
    m_diskCanonical = m_headCanonical;
    m_loadedTitle = currentTitle();
    showEditor();
    rebuildTree();
    rebuildHistory();
    updateWindowTitle();
}

void MainWindow::showEditor()
{
    m_readingHash.clear();
    if (m_history)
        m_history->setSelectedId({});
    if (m_sheetStack)
        m_sheetStack->setCurrentIndex(m_currentPath.isEmpty() ? 2 : 0);
    refreshDirtyState();
}

void MainWindow::showRevision(const QString& id)
{
    if (id == QLatin1String("working") || id.isEmpty()) {
        showEditor();
        return;
    }
    int index = -1;
    for (int i = 0; i < m_revisions.size(); ++i) {
        if (m_revisions.at(i).revision.hash == id) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return;
    if (index == 0 && !dirty()) {
        showEditor();
        m_history->setSelectedId(id);
        return;
    }

    const CachedRevision& cached = m_revisions.at(index);
    const textutil::ParsedPage parsed = textutil::parsePage(cached.canonical, currentTitle());
    const QString subject = cached.revision.subject.isEmpty() ? QString("Updated") : cached.revision.subject;
    m_readingHash = id;
    m_readBanner->setText(formatWhen(cached.revision.authored) + QStringLiteral("  ·  ") + subject);
    if (!cached.readable)
        m_reader->setPlainText("This version could not be read.");
    else
        m_reader->setPlainText(parsed.heading ? parsed.body : cached.canonical);
    {
        const QSignalBlocker blockVersion(m_modeVersion);
        const QSignalBlocker blockChanges(m_modeChanges);
        m_modeVersion->setChecked(true);
    }
    m_readStack->setCurrentIndex(0);
    m_sheetStack->setCurrentIndex(1);
    m_history->setSelectedId(id);
    m_record->setEnabled(false);
    m_recordAction->setEnabled(false);
}

void MainWindow::showChanges(bool changes)
{
    if (!changes || m_readingHash.isEmpty()) {
        if (m_readStack)
            m_readStack->setCurrentIndex(0);
        return;
    }
    int index = -1;
    for (int i = 0; i < m_revisions.size(); ++i) {
        if (m_revisions.at(i).revision.hash == m_readingHash) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return;
    const QString quiet = QStringLiteral("<p style='font-family:Bahnschrift,\"Segoe UI\";color:#5d6f78'>%1</p>");
    if (!m_revisions.at(index).readable)
        m_diff->setHtml(quiet.arg("This version could not be read."));
    else if (index == m_revisions.size() - 1)
        m_diff->setHtml(quiet.arg("This is the first version."));
    else if (!m_revisions.at(index + 1).readable)
        m_diff->setHtml(quiet.arg("The previous version could not be read."));
    else
        m_diff->setHtml(diffHtml(diffLines(m_revisions.at(index + 1).canonical, m_revisions.at(index).canonical)));
    m_readStack->setCurrentIndex(1);
}

void MainWindow::showChronicle()
{
    if (m_currentPath.isEmpty())
        return;
    QVector<ChronicleEntry> entries;
    const int count = m_revisions.size();
    for (int i = count - 1; i >= 0; --i) {
        const bool beginning = i == count - 1;
        const CachedRevision& cached = m_revisions.at(i);
        const int olderWords = beginning ? 0 : m_revisions.at(i + 1).words;
        const bool changed = cached.readable && (beginning || cached.canonical != m_revisions.at(i + 1).canonical);
        const textutil::ParsedPage parsed = textutil::parsePage(cached.canonical, currentTitle());
        ChronicleEntry entry;
        entry.when = formatWhen(cached.revision.authored);
        entry.subject = cached.revision.subject.isEmpty() ? QString("Updated") : cached.revision.subject;
        if (!cached.readable) {
            entry.detail = QStringLiteral("This version could not be read.");
            entry.text.clear();
        } else {
            entry.detail = textutil::evolutionSentence(cached.words, olderWords, beginning, changed);
            if (parsed.heading && parsed.title != currentTitle())
                entry.detail = parsed.title + QStringLiteral(" · ") + entry.detail;
            entry.text = parsed.heading ? parsed.body : cached.canonical;
        }
        entry.band = theme::band(count - 1 - i);
        entries.push_back(entry);
    }
    if (dirty()) {
        ChronicleEntry entry;
        entry.when = QStringLiteral("Now");
        entry.subject = QStringLiteral("Not recorded yet");
        entry.text = m_heading ? textutil::canonical(m_editor->toPlainText()) : composeLogical();
        entry.detail = wordLabel(textutil::wordCount(entry.text)) + QStringLiteral(" in the working copy.");
        entry.unrecorded = true;
        entry.band = theme::mist();
        entries.push_back(entry);
    }
    m_chronicle->setChronicle(currentTitle(), entries);
    m_rootStack->setCurrentIndex(2);
}

void MainWindow::leaveOverlay()
{
    if (m_rootStack->currentIndex() == 2) {
        m_rootStack->setCurrentIndex(m_vault.isOpen() ? 1 : 0);
        return;
    }
    if (!m_readingHash.isEmpty())
        showEditor();
}

void MainWindow::deleteCurrent()
{
    if (m_currentPath.isEmpty() || !m_vault.isOpen())
        return;
    const QString title = currentTitle();
    const auto answer = QMessageBox::question(this, "Delete page",
        "Delete \"" + title + "\"? The file will be removed from the vault.");
    if (answer != QMessageBox::Yes)
        return;
    m_saveTimer->stop();
    QString error;
    if (!m_vault.deletePage(m_currentPath, "Deleted " + title, &error)) {
        showError(error);
        return;
    }
    showEmptyPage();
    rebuildTree();
}

void MainWindow::createToday()
{
    if (!m_vault.isOpen())
        return;
    if (!flushWorkingCopy())
        return;
    bool existed = false;
    QString error;
    const QString path = m_vault.createJournal(QDate::currentDate(), &existed, &error);
    if (path.isEmpty()) {
        showError(error);
        return;
    }
    rebuildTree();
    loadPage(path);
}

void MainWindow::createNote(bool textFile)
{
    if (!m_vault.isOpen())
        return;
    bool ok = false;
    const QString title = QInputDialog::getText(this, textFile ? "New text file" : "New note", "Title", QLineEdit::Normal, {}, &ok);
    if (!ok)
        return;
    if (!flushWorkingCopy())
        return;
    QString error;
    const QString path = m_vault.createWrittenPage(title, textFile, &error);
    if (path.isEmpty()) {
        showError(error);
        return;
    }
    rebuildTree();
    loadPage(path);
}

void MainWindow::createJournalForDate()
{
    if (!m_vault.isOpen())
        return;
    QDialog dialog(this);
    dialog.setWindowTitle("Journal page");
    auto* date = new QDateEdit(QDate::currentDate(), &dialog);
    date->setCalendarPopup(true);
    date->setDisplayFormat("d MMMM yyyy");
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Open page");
    buttons->button(QDialogButtonBox::Cancel)->setObjectName("quiet");
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(new QLabel("Choose the day.", &dialog));
    layout->addWidget(date);
    layout->addWidget(buttons);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (!flushWorkingCopy())
        return;
    bool existed = false;
    QString error;
    const QString path = m_vault.createJournal(date->date(), &existed, &error);
    if (path.isEmpty()) {
        showError(error);
        return;
    }
    rebuildTree();
    loadPage(path);
}

void MainWindow::revealCurrentFolder()
{
    if (m_currentPath.isEmpty() || !m_vault.isOpen())
        return;
    const QString absolute = QFileInfo(QDir(m_vault.root()).filePath(m_currentPath)).absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(absolute));
}

void MainWindow::onTreeChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous)
{
    Q_UNUSED(previous);
    if (m_rebuildingTree || !current)
        return;
    const QString path = current->data(0, PathRole).toString();
    if (path.isEmpty() || path == m_currentPath)
        return;
    if (!flushWorkingCopy()) {
        selectTreePath(m_currentPath);
        return;
    }
    if (!loadPage(path))
        selectTreePath(m_currentPath);
}

void MainWindow::onTitleFinished()
{
    if (m_loading || m_currentPath.isEmpty() || journalOpen())
        return;
    const QString title = textutil::cleanTitle(m_title->text());
    if (title.isEmpty()) {
        const QSignalBlocker blocker(m_title);
        m_title->setText(m_loadedTitle);
        return;
    }
    if (!m_heading && title == m_loadedTitle)
        return;
    if (!m_heading)
        m_blankAfterHeading = true;
    m_heading = true;
    updateCurrentItemTitle();
    scheduleSave();
}

void MainWindow::updateCurrentItemTitle()
{
    if (m_rebuildingTree || m_currentPath.isEmpty())
        return;
    if (QTreeWidgetItem* item = findPageItem(m_tree->invisibleRootItem(), m_currentPath))
        item->setText(0, currentTitle());
}

void MainWindow::updateWindowTitle()
{
    if (!m_vault.isOpen())
        setWindowTitle("NoteGit");
    else if (m_currentPath.isEmpty())
        setWindowTitle(m_vault.name() + " — NoteGit");
    else
        setWindowTitle(currentTitle() + " — NoteGit");
}

void MainWindow::showError(const QString& message)
{
    if (message.trimmed().isEmpty())
        return;
    QMessageBox::warning(this, "NoteGit", message);
}

QString MainWindow::composeLogical() const
{
    return textutil::logicalContent(m_heading, currentTitle(), m_editor->toPlainText(), m_blankAfterHeading);
}

QString MainWindow::composeFile() const
{
    return textutil::toFileBytes(composeLogical());
}

QString MainWindow::currentTitle() const
{
    const QString title = textutil::cleanTitle(m_title->text());
    if (!title.isEmpty())
        return title;
    if (!m_loadedTitle.isEmpty())
        return m_loadedTitle;
    return QStringLiteral("Untitled");
}

QString MainWindow::desiredPath() const
{
    if (m_currentPath.isEmpty() || journalOpen() || !m_vault.isOpen())
        return m_currentPath;
    const QFileInfo info(m_currentPath);
    QString extension = info.suffix();
    if (extension.isEmpty())
        extension = QStringLiteral("md");
    QString directory = QDir::fromNativeSeparators(info.path());
    if (directory == ".")
        directory.clear();
    const QString fileName = textutil::slugify(currentTitle()) + "." + extension;
    const QString preferred = directory.isEmpty() ? fileName : directory + "/" + fileName;
    return m_vault.uniquePath(preferred, m_currentPath);
}

bool MainWindow::dirty() const
{
    if (m_currentPath.isEmpty())
        return false;
    if (!m_tracked)
        return true;
    return composeLogical() != m_headCanonical;
}

bool MainWindow::journalOpen() const
{
    return textutil::journalDateFromPath(m_currentPath);
}
