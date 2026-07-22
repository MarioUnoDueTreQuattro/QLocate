#include "searchresultsmodel.h"
#include "columnindex.h"

SearchResultsModel::SearchResultsModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int SearchResultsModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_items.size();
}

int SearchResultsModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return ColumnIndex::ColumnCount;
}

QVariant SearchResultsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size() || index.row() < 0) {
        return QVariant();
    }

    const FileItem &item = m_items.at(index.row());

    // Dati grezzi per l'ordinamento (usati dal Proxy Model)
    if (role == Qt::UserRole) {
        switch (index.column()) {
        case ColumnIndex::FileSize:
            return item.size;
        case ColumnIndex::LastModified:
            return item.modified;
        case ColumnIndex::Created:
            return item.created;
        default:
            break;
        }
    }

    // Dati per la visualizzazione standard
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case ColumnIndex::Filename:
            return item.name;
        case ColumnIndex::Ext:
            return item.type; // estensione
        case ColumnIndex::Path:
            return item.path;
        case ColumnIndex::FileSize:
            return item.size;
        case ColumnIndex::LastModified:
            return item.modified.isValid() ? item.modified.toString("yyyy-MM-dd hh:mm:ss") : QString();
        case ColumnIndex::Created:
            return item.created.isValid() ? item.created.toString("yyyy-MM-dd hh:mm:ss") : QString();
        case ColumnIndex::Type:
            return item.type;
        default:
            break;
        }
    }

    return QVariant();
}

QVariant SearchResultsModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        return ColumnIndex::headerName(section);
    }

    return QVariant();
}