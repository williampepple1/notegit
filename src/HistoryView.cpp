#include "HistoryView.h"

#include "Theme.h"

#include <QEnterEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

#include <cmath>
#include <functional>

namespace {

int bandExtra(int magnitude)
{
    if (magnitude <= 0)
        return 0;
    const double grown = 8.0 * std::log2(static_cast<double>(magnitude) + 1.0);
    return std::min(36, static_cast<int>(std::lround(grown)));
}

} // namespace

class HistoryView::Row : public QWidget {
public:
    Row(const HistoryEntry& entry, int extraHeight, std::function<void(const QString&)> activate, QWidget* parent)
        : QWidget(parent)
        , m_id(entry.id)
        , m_band(entry.band)
        , m_unrecorded(entry.unrecorded)
        , m_activate(std::move(activate))
    {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(64 + extraHeight);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
        auto* layout = new QVBoxLayout(this);
        layout->setContentsMargins(22, 10, 12, 10);
        layout->setSpacing(2);

        auto* when = new QLabel(entry.when, this);
        when->setFont(theme::interfaceFont(8));
        when->setStyleSheet("color: #5d6f78; background: transparent;");

        auto* subject = new QLabel(entry.subject, this);
        subject->setWordWrap(true);
        subject->setFont(theme::interfaceFont(10));
        subject->setStyleSheet("color: #172028; background: transparent;");

        m_meta = new QLabel(entry.meta, this);
        m_meta->setFont(theme::interfaceFont(8));
        m_meta->setStyleSheet("color: #5d6f78; background: transparent;");

        layout->addWidget(when);
        layout->addWidget(subject);
        layout->addWidget(m_meta);
        layout->addStretch();
        setToolTip(entry.subject + "\n" + entry.meta);
    }

    QString id() const { return m_id; }

    void setMeta(const QString& meta)
    {
        m_meta->setText(meta);
        setToolTip("Not recorded yet\n" + meta);
    }

    void setSelected(bool selected)
    {
        if (m_selected == selected)
            return;
        m_selected = selected;
        update();
    }

protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && m_activate)
            m_activate(m_id);
        QWidget::mousePressEvent(event);
    }

    void enterEvent(QEnterEvent* event) override
    {
        m_hover = true;
        update();
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override
    {
        m_hover = false;
        update();
        QWidget::leaveEvent(event);
    }

    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        if (m_selected)
            painter.fillRect(rect(), QColor("#f4f7f5"));
        else if (m_hover)
            painter.fillRect(rect(), QColor("#e7eeea"));

        if (m_unrecorded) {
            painter.setPen(QPen(theme::mist(), 1, Qt::DashLine));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(QRect(3, 6, 6, height() - 12));
        } else {
            painter.fillRect(QRect(0, 0, 10, height()), m_band);
        }
        painter.setPen(QColor("#d5e0da"));
        painter.drawLine(12, height() - 1, width(), height() - 1);
    }

private:
    QString m_id;
    QColor m_band;
    bool m_unrecorded = false;
    bool m_selected = false;
    bool m_hover = false;
    QLabel* m_meta = nullptr;
    std::function<void(const QString&)> m_activate;
};

HistoryView::HistoryView(QWidget* parent)
    : QScrollArea(parent)
{
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_container = new QWidget(this);
    m_container->setStyleSheet("background: #e7eeea;");
    m_layout = new QVBoxLayout(m_container);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
    m_empty = new QLabel("Nothing recorded yet. Record a version when you want this thought to have a beginning.", m_container);
    m_empty->setWordWrap(true);
    m_empty->setFont(theme::interfaceFont(9));
    m_empty->setStyleSheet("color: #5d6f78; background: transparent; padding: 8px 4px 12px 2px;");
    setWidget(m_container);
    setRecorded({});
}

void HistoryView::setRecorded(const QVector<HistoryEntry>& entries)
{
    m_entries = entries;
    rebuild();
}

void HistoryView::setWorking(bool visible, const QString& meta)
{
    if (visible && m_workingVisible && m_working) {
        m_workingMeta = meta;
        m_working->setMeta(meta);
        return;
    }
    if (!visible && !m_workingVisible)
        return;
    m_workingVisible = visible;
    m_workingMeta = meta;
    rebuild();
}

void HistoryView::setSelectedId(const QString& id)
{
    m_selectedId = id;
    select(id);
}

void HistoryView::select(const QString& id)
{
    if (m_working)
        m_working->setSelected(m_working->id() == id);
    for (Row* row : m_rows)
        row->setSelected(row->id() == id);
}

void HistoryView::rebuild()
{
    while (QLayoutItem* item = m_layout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            if (widget == m_empty)
                widget->hide();
            else
                delete widget;
        }
        delete item;
    }
    m_rows.clear();
    m_working = nullptr;

    if (m_workingVisible) {
        HistoryEntry entry;
        entry.id = QStringLiteral("working");
        entry.when = QStringLiteral("Now");
        entry.subject = QStringLiteral("Not recorded yet");
        entry.meta = m_workingMeta;
        entry.unrecorded = true;
        entry.band = theme::mist();
        m_working = new Row(entry, 0, [this](const QString& id) { emit entryActivated(id); }, m_container);
        m_layout->addWidget(m_working);
    }

    if (m_entries.isEmpty()) {
        m_empty->show();
        m_layout->addWidget(m_empty);
    }

    for (const HistoryEntry& entry : m_entries) {
        auto* row = new Row(entry, bandExtra(entry.magnitude), [this](const QString& id) { emit entryActivated(id); }, m_container);
        m_rows.push_back(row);
        m_layout->addWidget(row);
    }
    m_layout->addStretch();
    select(m_selectedId);
}
