#ifndef TOOLTIPBLOCKER_H
#define TOOLTIPBLOCKER_H

#include <QEvent>
#include <QObject>

class ToolTipBlocker : public QObject
{
    Q_OBJECT

public:
    explicit ToolTipBlocker(QObject *parent = nullptr) : QObject(parent) {}
    // Tooltips of these widgets are always shown
    void addExcludedWidget(QObject *widget) { m_excludedWidgets.append(widget); }
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        // Returning true stops the event, so no tooltip is shown
        if (event->type() == QEvent::ToolTip
            && !m_toolTipsEnabled
            && !m_excludedWidgets.contains(watched))
            return true;
        return QObject::eventFilter(watched, event);
    }

public slots:
    void setToolTipsEnabled(bool enabled) { m_toolTipsEnabled = enabled; }

private:
    bool m_toolTipsEnabled = true;
    QList<QObject *> m_excludedWidgets;
};

#endif // TOOLTIPBLOCKER_H
