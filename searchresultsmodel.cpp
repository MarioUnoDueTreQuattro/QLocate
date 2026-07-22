#include "searchresultsmodel.h"
#include <QFileInfo>
#include <QLocale>

SearchResultsModel::SearchResultsModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int SearchResultsModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;

    return m_items.size();
}

int SearchResultsModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;

    return ColumnCount;
}

// IMPLEMENTAZIONE DI data()
QVariant SearchResultsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid())
        return QVariant();

    if (index.row() < 0 || index.row() >= m_items.size())
        return QVariant();

    const FileItem &item = m_items.at(index.row());

    // Gestione della visualizzazione del testo nella tabella
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case NameColumn:
            return item.name;
        case PathColumn:
            return item.path;
        case SizeColumn:
            // Formattazione della dimensione leggibile (es. "1.2 MB")
            return QLocale().formattedDataSize(item.size);
        case ModifiedColumn:
            return item.modified.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss"));
        case CreatedColumn:
            return item.created.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss"));
        case TypeColumn:
            return item.type;
        case ExtensionColumn:
            return item.extension;
        default:
            return QVariant();
        }
    }

    // Allineamento del testo: i numeri a destra, il testo a sinistra
    if (role == Qt::TextAlignmentRole) {
        if (index.column() == SizeColumn) {
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        }
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
    }

    return QVariant();
}

QVariant SearchResultsModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        switch (section) {
        case NameColumn:      return tr("Name");
        case PathColumn:      return tr("Path");
        case SizeColumn:      return tr("Size");
        case ModifiedColumn:  return tr("Date Modified");
        case CreatedColumn:   return tr("Date Created");
        case TypeColumn:      return tr("Type");
        case ExtensionColumn: return tr("Extension");
        default:              return QVariant();
        }
    }
    return QAbstractTableModel::headerData(section, orientation, role);
}

void SearchResultsModel::setItems(const QVector<FileItem> &items)
{
    beginResetModel();
    m_items = items;
    endResetModel();
}

void SearchResultsModel::addItem(const FileItem &item)
{
    int row = m_items.size();
    beginInsertRows(QModelIndex(), row, row);
    m_items.append(item);
    endInsertRows();
}

void SearchResultsModel::clear()
{
    beginResetModel();
    m_items.clear();
    endResetModel();
}