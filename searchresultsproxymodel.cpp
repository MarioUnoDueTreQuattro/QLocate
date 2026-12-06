#include "searchresultsproxymodel.h"
#include "columnindex.h"
#include <QDateTime>
SearchResultsProxyModel::SearchResultsProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    m_filterColumns.insert(ColumnIndex::Name);
    m_filterColumns.insert(ColumnIndex::Path);
    setFilterCaseSensitivity(Qt::CaseInsensitive);
}

void SearchResultsProxyModel::setFilterPattern(const QString &pattern)
{
    //qDebug() << __PRETTY_FUNCTION__;
    const QString trimmedPattern = pattern.trimmed();
    if (m_filterPattern == trimmedPattern)
    {
        return;
    }
    m_filterPattern = trimmedPattern;
    invalidateRowsFilter(); // Aggiorna istantaneamente la vista sulle righe
}

void SearchResultsProxyModel::setFilterColumns(const QSet<int> &columns)
{
    if (m_filterColumns == columns)
    {
        return;
    }
    m_filterColumns = columns;
    invalidateRowsFilter();
}

void SearchResultsProxyModel::setSizeFilter(SizeCondition condition, qint64 bytes)
{
    if (m_sizeCondition == condition && m_sizeThresholdBytes == bytes)
    {
        return;
    }
    m_sizeCondition = condition;
    m_sizeThresholdBytes = bytes;
    invalidateRowsFilter();
}

bool SearchResultsProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    // 0. Filtro tipo risultato (file / cartelle)
    if (m_resultType != SearchResultsModel::ResultType::All)
    {
        const QModelIndex idx = sourceModel()->index(sourceRow, ColumnIndex::Name, sourceParent);
        const bool isDir = sourceModel()->data(idx, SearchResultsModel::IsDirectoryRole).toBool();
        if (m_resultType == SearchResultsModel::ResultType::FilesOnly && isDir)
            return false;
        if (m_resultType == SearchResultsModel::ResultType::DirsOnly && !isDir)
            return false;
    }
    // 1. Se c'è un filtro sulla dimensione e la riga non lo supera, scarta subito
    if (m_sizeCondition != SizeCondition::None)
    {
        QModelIndex sizeIdx = sourceModel()->index(sourceRow, ColumnIndex::Size, sourceParent);
        qint64 fileSize = sourceModel()->data(sizeIdx, Qt::UserRole).toLongLong();
        if (m_sizeCondition == SizeCondition::GreaterOrEqual && fileSize < m_sizeThresholdBytes)
        {
            return false;
        }
        if (m_sizeCondition == SizeCondition::LessOrEqual && fileSize > m_sizeThresholdBytes)
        {
            return false;
        }
    }
    // 2. Se non c'è testo da cercare, accetta la riga
    if (m_filterPattern.isEmpty())
    {
        return true;
    }
    // 3. Se nessuna colonna è selezionata, accetta la riga
    if (m_filterColumns.isEmpty())
    {
        return true;
    }
    // 4. Cerca il testo nelle colonne abilitate
    for (int column : m_filterColumns)
    {
        QModelIndex index = sourceModel()->index(sourceRow, column, sourceParent);
        QString cellText = sourceModel()->data(index, Qt::DisplayRole).toString();
        if (cellText.contains(m_filterPattern, filterCaseSensitivity()))
        {
            return true;
        }
    }
    return false;
}
bool SearchResultsProxyModel::lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const
{
    int column = sourceLeft.column();
    // 1. Ordinamento numerico per la colonna Dimensione (byte grezzi)
    if (column == ColumnIndex::Size)
    {
        qint64 leftBytes = sourceModel()->data(sourceLeft, Qt::UserRole).toLongLong();
        qint64 rightBytes = sourceModel()->data(sourceRight, Qt::UserRole).toLongLong();
        return leftBytes < rightBytes;
    }
    // 2. Ordinamento cronologico per le colonne Data Modifica e Data Creazione
    if (column == ColumnIndex::Modified || column == ColumnIndex::Created)
    {
        QDateTime leftDate = sourceModel()->data(sourceLeft, Qt::UserRole).toDateTime();
        QDateTime rightDate = sourceModel()->data(sourceRight, Qt::UserRole).toDateTime();
        return leftDate < rightDate;
    }
    // 3. Fallback standard per le colonne di testo (Name, Path, Extension, Type)
    return QSortFilterProxyModel::lessThan(sourceLeft, sourceRight);
}
void SearchResultsProxyModel::setResultType(SearchResultsModel::ResultType type)
{
    if (m_resultType == type)
        return;
    m_resultType = type;
    invalidateRowsFilter();
}