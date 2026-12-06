#ifndef SEARCHRESULTSMODEL_H
#define SEARCHRESULTSMODEL_H

#include <QAbstractTableModel>
#include <QVector>
#include <QMimeData>
#include <QHash>
#include <QIcon>
#include "columnindex.h"
#include "fileitem.h"

class SearchResultsModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum class ResultType
    {
        All,
        FilesOnly,
        DirsOnly
    };
        enum CustomRole
    {
        FullPathRole = Qt::UserRole + 1,  // directory + '/' + file name
        RawSizeRole,                       // size in bytes (qint64)
        IsDirectoryRole                   // bool: true se l'item è una directory
    };

    // ...
    // enum Column
    // {
    // NameColumn = 0,
    // PathColumn,
    // TypeColumn,
    // ExtensionColumn,
    // SizeColumn,        // Index 4: Ora corrisponde perfettamente alla colonna Size!
    // ModifiedColumn,
    // CreatedColumn,
    // ColumnCount        // Totale colonne (7)
    // };
    explicit SearchResultsModel(QObject *parent = nullptr);
    // Metodi obbligatori da sovrascrivere per QAbstractTableModel
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QMimeData *mimeData(const QModelIndexList &indexes) const override;
    // Metodi per la gestione dei dati
    void setItems(const QVector<FileItem> &items);
    void addItems(const QVector<FileItem> &newItems);
    void clear();
    void addItem(const FileItem &item);
    bool removeRows(int row, int count, const QModelIndex &parent = QModelIndex()) override;
private:
    void clearCache();
    QVector<FileItem> m_items;
    mutable QHash<QString, QIcon> m_iconCache;
};

#endif // SEARCHRESULTSMODEL_H