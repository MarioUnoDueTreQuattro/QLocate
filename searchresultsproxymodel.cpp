#include "searchresultsproxymodel.h"
#include "columnindex.h"

SearchResultsProxyModel::SearchResultsProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    m_filterColumns.insert(ColumnIndex::Name);
    m_filterColumns.insert(ColumnIndex::Path);
    setFilterCaseSensitivity(Qt::CaseInsensitive);
}

void SearchResultsProxyModel::setFilterPattern(const QString &pattern)
{
    qDebug() << __PRETTY_FUNCTION__;
    const QString trimmedPattern = pattern.trimmed();
    if (m_filterPattern == trimmedPattern) {
        return;
    }

    m_filterPattern = trimmedPattern;
    invalidateRowsFilter(); // Aggiorna istantaneamente la vista sulle righe
}

void SearchResultsProxyModel::setFilterColumns(const QSet<int> &columns)
{
    if (m_filterColumns == columns) {
        return;
    }

    m_filterColumns = columns;
    invalidateRowsFilter();
}

void SearchResultsProxyModel::setSizeFilter(SizeCondition condition, qint64 bytes)
{
    if (m_sizeCondition == condition && m_sizeThresholdBytes == bytes) {
        return;
    }

    m_sizeCondition = condition;
    m_sizeThresholdBytes = bytes;
    invalidateRowsFilter();
}

bool SearchResultsProxyModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    // 1. Se c'è un filtro sulla dimensione e la riga non lo supera, scarta subito
    // if (m_sizeCondition != SizeCondition::None) {
    //     QModelIndex sizeIdx = sourceModel()->index(sourceRow, ColumnIndex::Size, sourceParent);
    //     qint64 fileSize = sourceModel()->data(sizeIdx, Qt::UserRole).toLongLong();

    //     if (m_sizeCondition == SizeCondition::GreaterOrEqual && fileSize < m_sizeThresholdBytes) {
    //         return false;
    //     }
    //     if (m_sizeCondition == SizeCondition::LessOrEqual && fileSize > m_sizeThresholdBytes) {
    //         return false;
    //     }
    // }

    // 2. Se non c'è testo da cercare, accetta la riga
    if (m_filterPattern.isEmpty()) {
        return true;
    }

    // 3. Se nessuna colonna è selezionata, accetta la riga
    if (m_filterColumns.isEmpty()) {
        return true;
    }

    // 4. Cerca il testo nelle colonne abilitate
    for (int column : m_filterColumns) {
        QModelIndex index = sourceModel()->index(sourceRow, column, sourceParent);
        QString cellText = sourceModel()->data(index, Qt::DisplayRole).toString();

        if (cellText.contains(m_filterPattern, filterCaseSensitivity())) {
            return true;
        }
    }

    return false;
}