#ifndef FILEITEMDELEGATE_H
#define FILEITEMDELEGATE_H

#include <QStyledItemDelegate>

class FileItemDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit FileItemDelegate(QObject *parent = nullptr);

    void setSearchPattern(const QString &pattern);

    // Formattazione testo e disegno personalizzato
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;

    // Gestione dei Tooltip per testo eliso (...)
    bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option, const QModelIndex &index) override;

private:
    QString formatFileSize(qint64 bytes) const;

    QString m_searchPattern;
};

#endif // FILEITEMDELEGATE_H