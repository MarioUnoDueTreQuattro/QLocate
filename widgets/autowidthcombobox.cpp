#include "autowidthcombobox.h"

#include <QAbstractItemView>
#include <QScrollBar>

AutoWidthComboBox::AutoWidthComboBox(QWidget *parent)
    : QComboBox(parent)
{
}

void AutoWidthComboBox::showPopup()
{
    int contentWidth = view()->sizeHintForColumn(0);
    if (count() > maxVisibleItems())
    {
        contentWidth += view()->verticalScrollBar()->sizeHint().width();
    }
    view()->setMinimumWidth(qMax(width(), contentWidth));
    QComboBox::showPopup();
}