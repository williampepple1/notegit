#include "ChronicleView.h"

#include "Theme.h"

#include <QAbstractTextDocumentLayout>
#include <QFrame>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

namespace {

void fitBody(QPlainTextEdit* body)
{
    const int height = std::max(28, static_cast<int>(body->document()->size().height()) + 8);
    if (body->height() != height)
        body->setFixedHeight(height);
}

} // namespace

ChronicleView::ChronicleView(QWidget* parent)
    : QWidget(parent)
{
    setObjectName("board");
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(28, 22, 28, 22);
    root->setSpacing(16);

    auto* back = new QPushButton("Back to the page", this);
    back->setObjectName("quiet");
    back->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    connect(back, &QPushButton::clicked, this, &ChronicleView::backRequested);

    auto* kicker = new QLabel("From the beginning", this);
    kicker->setObjectName("kicker");
    kicker->setFont(theme::interfaceFont(9));

    m_title = new QLabel(this);
    m_title->setFont(theme::writingFont(22));
    m_title->setWordWrap(true);

    auto* order = new QLabel("Oldest first.", this);
    order->setObjectName("quiet");
    order->setFont(theme::interfaceFont(9));

    root->addWidget(back, 0, Qt::AlignLeft);
    root->addWidget(kicker);
    root->addWidget(m_title);
    root->addWidget(order);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea { background: #e7eeea; border: none; }");
    m_cardHost = new QWidget(scroll);
    m_cardHost->setStyleSheet("background: #e7eeea;");
    m_cards = new QVBoxLayout(m_cardHost);
    m_cards->setContentsMargins(0, 8, 8, 8);
    m_cards->setSpacing(16);
    scroll->setWidget(m_cardHost);
    root->addWidget(scroll, 1);
}

void ChronicleView::setChronicle(const QString& pageTitle, const QVector<ChronicleEntry>& entries)
{
    m_title->setText(pageTitle);
    while (QLayoutItem* item = m_cards->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    if (entries.isEmpty()) {
        auto* empty = new QLabel("Nothing recorded yet. Record a version, then read it here from the beginning.", m_cardHost);
        empty->setWordWrap(true);
        empty->setFont(theme::interfaceFont(10));
        empty->setStyleSheet("color: #5d6f78;");
        m_cards->addWidget(empty);
        m_cards->addStretch();
        return;
    }

    for (const ChronicleEntry& entry : entries) {
        auto* card = new QFrame(m_cardHost);
        card->setObjectName("card");
        const QString border = entry.unrecorded ? QString("#8ea099") : entry.band.name();
        card->setStyleSheet(QString("QFrame#card { background: #f7faf8; border: 1px solid #d5e0da; border-left: 4px solid %1; }").arg(border));
        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(6);

        auto* when = new QLabel(entry.when, card);
        when->setObjectName("kicker");
        when->setFont(theme::interfaceFont(8));

        auto* subject = new QLabel(entry.subject, card);
        subject->setWordWrap(true);
        subject->setFont(theme::interfaceFont(12));
        subject->setStyleSheet("color: #172028; background: transparent;");

        auto* detail = new QLabel(entry.detail, card);
        detail->setWordWrap(true);
        detail->setObjectName("quiet");
        detail->setFont(theme::interfaceFont(9));

        auto* body = new QPlainTextEdit(card);
        body->setObjectName("chronicleBody");
        body->setPlainText(entry.text.isEmpty() ? QString("(Empty page)") : entry.text);
        body->setReadOnly(true);
        body->setFrameStyle(QFrame::NoFrame);
        body->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        body->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        body->setFont(theme::writingFont(13));
        body->document()->setDocumentMargin(0);
        fitBody(body);
        connect(body->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, body, [body](const QSizeF&) {
            fitBody(body);
        });

        layout->addWidget(when);
        layout->addWidget(subject);
        layout->addWidget(detail);
        layout->addWidget(body);
        m_cards->addWidget(card);
    }
    m_cards->addStretch();
}
