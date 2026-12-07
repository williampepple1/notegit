#pragma once

#include <QColor>
#include <QString>
#include <QVector>
#include <QWidget>

struct ChronicleEntry {
    QString when;
    QString subject;
    QString detail;
    QString text;
    QColor band;
    bool unrecorded = false;
};

class ChronicleView : public QWidget {
    Q_OBJECT

public:
    explicit ChronicleView(QWidget* parent = nullptr);
    void setChronicle(const QString& pageTitle, const QVector<ChronicleEntry>& entries);

signals:
    void backRequested();

private:
    class QLabel* m_title = nullptr;
    class QVBoxLayout* m_cards = nullptr;
    class QWidget* m_cardHost = nullptr;
};
