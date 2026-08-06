#include "searchproxymodel.h"
#include "searchresultsmodel.h"

SearchProxyModel::SearchProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    // Abilita la distinzione case-insensitive per il filtraggio
    setFilterCaseSensitivity(Qt::CaseInsensitive);
}

bool SearchProxyModel::lessThan(const QModelIndex &source_left, const QModelIndex &source_right) const
{
   qDebug() << "lessThan col:" << source_left.column() << "Expected SizeCol:" << SearchResultsModel::SizeColumn;
   // Per le colonne Size, Modified e Created usiamo il dato grezzo memorizzato in Qt::UserRole
    int column = source_left.column();
    if (column == SearchResultsModel::SizeColumn ||
        column == SearchResultsModel::ModifiedColumn ||
        column == SearchResultsModel::CreatedColumn)
    {
        QVariant leftData = sourceModel()->data(source_left, Qt::UserRole);
        QVariant rightData = sourceModel()->data(source_right, Qt::UserRole);
qDebug() << "Comparing bytes:" << leftData << "vs" << rightData;
        if (column == SearchResultsModel::SizeColumn) {
            return leftData.toLongLong() < rightData.toLongLong();
        }
        if (column == SearchResultsModel::ModifiedColumn || column == SearchResultsModel::CreatedColumn) {
            return leftData.toDateTime() < rightData.toDateTime();
        }
    }

    // Comportamento predefinito per le altre colonne (confronto stringhe)
    return QSortFilterProxyModel::lessThan(source_left, source_right);
}