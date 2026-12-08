#include "csvexporter.h"

#include "searchresultsmodel.h"
#include <QAbstractItemModel>
#include <QFile>
#include <QUrl>
#include <QMap>
#include <QSet>
#include <QStringConverter>
#include <QTextStream>
#include <algorithm>

namespace
{

// Return raw byte count when useRawSize is true; otherwise use display text
QString cellTextForExport(const QAbstractItemModel *model,
    const QModelIndex &index,
    bool useRawSize)
{
    if (model == nullptr || !index.isValid())
        return QString();
    if (useRawSize && index.column() == ColumnIndex::Size)
    {
        const QVariant rawSize = index.data(SearchResultsModel::RawSizeRole);
        if (rawSize.isValid())
        {
            const qint64 bytes = rawSize.toLongLong();
            if (bytes >= 0)
                return QString::number(bytes);
        }
    }
    return model->data(index, Qt::DisplayRole).toString();
}
} // namespace

CsvExporter::CsvExporter()
    : m_separator(QLatin1Char(';')),
      m_includeHeader(true)
{
}

void CsvExporter::setSeparator(QChar separator)
{
    m_separator = separator;
}

void CsvExporter::setIncludeHeader(bool includeHeader)
{
    m_includeHeader = includeHeader;
}

QString CsvExporter::escapeField(const QString &text) const
{
    // Quote the field if it contains separator, quotes or line breaks
    const bool needsQuotes = text.contains(m_separator)
        || text.contains(QLatin1Char('"'))
        || text.contains(QLatin1Char('\n'))
        || text.contains(QLatin1Char('\r'));
    if (!needsQuotes)
        return text;
    QString escaped = text;
    escaped.replace(QLatin1Char('"'), QLatin1String("\"\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

QString CsvExporter::toCsv(const QAbstractItemModel *model, bool useRawSize) const
{
    QString result;
    if (model == nullptr)
        return result;
    const int rowCount = model->rowCount();
    const int columnCount = model->columnCount();
    if (m_includeHeader)
    {
        for (int column = 0; column < columnCount; ++column)
        {
            if (column > 0)
                result += m_separator;
            result += escapeField(
                    model->headerData(column, Qt::Horizontal).toString());
        }
        result += QLatin1Char('\n');
    }
    for (int row = 0; row < rowCount; ++row)
    {
        for (int column = 0; column < columnCount; ++column)
        {
            if (column > 0)
                result += m_separator;
            const QModelIndex index = model->index(row, column);
            result += escapeField(cellTextForExport(model, index, useRawSize));
            // result += escapeField(model->data(index).toString());
        }
        result += QLatin1Char('\n');
    }
    return result;
}

QString CsvExporter::toCsv(const QAbstractItemModel *model,
    const QModelIndexList &indexes, bool useRawSize) const
{
    QString result;
    if (model == nullptr || indexes.isEmpty())
        return result;
    // row -> (column -> text); QMap keeps row and column keys ordered
    QMap<int, QMap<int, QString>> cells;
    QMap<int, bool> usedColumns;
    for (int i = 0; i < indexes.size(); ++i)
    {
        const QModelIndex &index = indexes.at(i);
        cells[index.row()][index.column()] = cellTextForExport(model, index, useRawSize);
        // cells[index.row()][index.column()] = model->data(index).toString();
        usedColumns[index.column()] = true;
    }
    const QList<int> columns = usedColumns.keys();
    if (m_includeHeader)
    {
        for (int i = 0; i < columns.size(); ++i)
        {
            if (i > 0)
                result += m_separator;
            result += escapeField(
                    model->headerData(columns.at(i), Qt::Horizontal).toString());
        }
        result += QLatin1Char('\n');
    }
    const QList<int> rows = cells.keys();
    for (int r = 0; r < rows.size(); ++r)
    {
        const QMap<int, QString> &rowCells = cells[rows.at(r)];
        for (int c = 0; c < columns.size(); ++c)
        {
            if (c > 0)
                result += m_separator;
            // Unselected cells inside the grid are left empty
            result += escapeField(rowCells.value(columns.at(c)));
        }
        result += QLatin1Char('\n');
    }
    return result;
}

bool CsvExporter::saveToFile(const QString &text, const QString &filePath,
    QString *errorMessage) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        if (errorMessage != nullptr)
            *errorMessage = file.errorString();
        return false;
    }
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    // BOM makes Excel recognize UTF-8 correctly
    stream.setGenerateByteOrderMark(true);
    stream << text;
    stream.flush();
    return true;
}

QString CsvExporter::toPathList(const QAbstractItemModel *model,
    const QList<int> &rows,
    QChar separator) const
{
    QString result;
    if (model == nullptr)
        return result;
    result.reserve(rows.size() * 80);
    for (int i = 0; i < rows.size(); ++i)
    {
        const QModelIndex index = model->index(rows.at(i), 0);
        result += model->data(index, SearchResultsModel::FullPathRole).toString();
        result += separator;
    }
    return result;
}

QList<int> CsvExporter::rowsFromIndexes(const QModelIndexList &indexes)
{
    QSet<int> seenRows;
    QList<int> rows;
    for (int i = 0; i < indexes.size(); ++i)
    {
        const int row = indexes.at(i).row();
        if (!seenRows.contains(row))
        {
            seenRows.insert(row);
            rows.append(row);
        }
    }
    std::sort(rows.begin(), rows.end());
    return rows;
}

QList<int> CsvExporter::allRows(const QAbstractItemModel *model)
{
    QList<int> rows;
    if (model == nullptr)
        return rows;
    const int rowCount = model->rowCount();
    rows.reserve(rowCount);
    for (int row = 0; row < rowCount; ++row)
        rows.append(row);
    return rows;
}

QList<QUrl> CsvExporter::toUrlList(const QAbstractItemModel *model,
    const QList<int> &rows) const
{
    QList<QUrl> urls;
    if (model == nullptr)
        return urls;
    urls.reserve(rows.size());
    for (int i = 0; i < rows.size(); ++i)
    {
        const QModelIndex index = model->index(rows.at(i), 0);
        const QString fullPath =
            model->data(index, SearchResultsModel::FullPathRole).toString();
        urls.append(QUrl::fromLocalFile(fullPath));
    }
    return urls;
}