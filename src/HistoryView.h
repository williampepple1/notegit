#pragma once

#include <QColor>
#include <QScrollArea>
#include <QString>
#include <QVector>

struct HistoryEntry {
    QString id;
    QString when;
    QString subject;
    QString meta;
    int magnitude = 0;
    QColor band;
    bool unrecorded = false;
};

class HistoryView : public QScrollArea {
    Q_OBJECT

public:
    explicit HistoryView(QWidget* parent = nullptr);

    void setRecorded(const QVector<HistoryEntry>& entries);
    void setWorking(bool visible, const QString& meta);
    void setSelectedId(const QString& id);

signals:
    void entryActivated(const QString& id);

private:
    class Row;
    void rebuild();
    void select(const QString& id);

    QWidget* m_container = nullptr;
    class QVBoxLayout* m_layout = nullptr;
    class QLabel* m_empty = nullptr;
    Row* m_working = nullptr;
    QVector<Row*> m_rows;
    QVector<HistoryEntry> m_entries;
    QString m_selectedId;
    bool m_workingVisible = false;
    QString m_workingMeta;
};
