#ifndef CSVEXPORTER_H
#define CSVEXPORTER_H

#include <QChar>
#include <QModelIndexList>
#include <QString>

class QAbstractItemModel;

// Converts model data to CSV text. No GUI dependencies.
class CsvExporter
{
public:
    CsvExporter();

    // Unique rows of the given indexes, sorted ascending
    static QList<int> rowsFromIndexes(const QModelIndexList &indexes);

    // All rows of the model, in model order
    static QList<int> allRows(const QAbstractItemModel *model);
    void setSeparator(QChar separator);
    void setIncludeHeader(bool includeHeader);

    // Whole model
    QString toCsv(const QAbstractItemModel *model) const;

    // Only the given cells (e.g. the selection of a view)
    QString toCsv(const QAbstractItemModel *model,
        const QModelIndexList &indexes) const;

    bool saveToFile(const QString &text, const QString &filePath,
        QString *errorMessage) const;

    // Builds a plain list of full paths, one per row.
    // The model must answer to SearchResultsModel::FullPathRole.
    //QString toPathList(const QAbstractItemModel *model, const QModelIndexList &indexes, QChar separator) const;
    QString toPathList(const QAbstractItemModel *model,
        const QList<int> &rows,
        QChar separator) const;
    QList<QUrl> toUrlList(const QAbstractItemModel *model,
        const QList<int> &rows) const;

private:
    QString escapeField(const QString &text) const;
    QChar m_separator;
    bool m_includeHeader;
};

#endif // CSVEXPORTER_H