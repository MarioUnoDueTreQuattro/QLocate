#include "fileitemdelegate.h"
#include "searchresultsmodel.h"

#include <QAbstractItemView>
#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>
#include <QApplication>

FileItemDelegate::FileItemDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void FileItemDelegate::setSearchPattern(const QString &pattern)
{
    m_searchPattern = pattern;
}

QString FileItemDelegate::formatFileSize(qint64 bytes) const
{
    if (bytes < 1024) {
        return QString("%1 B").arg(bytes);
    }

    double size = bytes / 1024.0;
    if (size < 1024.0) {
        return QString("%1 KB").arg(size, 0, 'f', 1);
    }

    size /= 1024.0;
    if (size < 1024.0) {
        return QString("%1 MB").arg(size, 0, 'f', 2);
    }

    size /= 1024.0;
    return QString("%1 GB").arg(size, 0, 'f', 2);
}

void FileItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
    // Se la colonna è la dimensione del file, applichiamo la nostra formattazione custom
    // if (index.column() == SearchResultsModel::SizeColumn) {
    //     QStyleOptionViewItem opt = option;
    //     initStyleOption(&opt, index);

    //     qint64 bytes = index.data(Qt::UserRole).toLongLong();
    //     opt.text = formatFileSize(bytes);

    //     // Allineamento a destra per i numeri
    //     opt.displayAlignment = Qt::AlignRight | Qt::AlignVCenter;

    //     QApplication::style()->drawControl(QStyle::CE_ItemViewItem, &opt, painter);
    //     return;
    // }

    // Per le altre colonne usiamo il rendering standard di base (o l'highlighting personalizzato)
    QStyledItemDelegate::paint(painter, option, index);
}

bool FileItemDelegate::helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option, const QModelIndex &index)
{
    if (event && event->type() == QEvent::ToolTip) {
        // Verifichiamo se il testo della cella è effettivamente eliso (tagliato)
        QRect textRect = option.widget->style()->subElementRect(QStyle::SE_ItemViewItemText, &option, option.widget);
        QString text = index.data(Qt::DisplayRole).toString();

        QFontMetrics fontMetrics(option.font);
        int textWidth = fontMetrics.horizontalAdvance(text);

        // Se la larghezza del testo supera lo spazio visibile nella cella, mostriamo il ToolTip
        if (textWidth > textRect.width()) {
            QToolTip::showText(event->globalPos(), text, view);
            return true;
        } else {
            QToolTip::hideText();
        }
    }

    return QStyledItemDelegate::helpEvent(event, view, option, index);
}