#ifndef SEARCHRESULTSPROXYMODEL_H
#define SEARCHRESULTSPROXYMODEL_H

#include <QSortFilterProxyModel>
#include <QSet>

class SearchResultsProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT

public:
    enum class SizeCondition { None, GreaterOrEqual, LessOrEqual };

    explicit SearchResultsProxyModel(QObject *parent = nullptr);

    void setFilterPattern(const QString &pattern);
    void setFilterColumns(const QSet<int> &columns);
    void setSizeFilter(SizeCondition condition, qint64 bytes);

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

    // AGGIUNGI QUESTA RIGA:
    bool lessThan(const QModelIndex &sourceLeft, const QModelIndex &sourceRight) const override;

private:
    QSet<int> m_filterColumns;
    QString m_filterPattern;
    SizeCondition m_sizeCondition{SizeCondition::None};
    qint64 m_sizeThresholdBytes{0};
};

#endif // SEARCHRESULTSPROXYMODEL_H