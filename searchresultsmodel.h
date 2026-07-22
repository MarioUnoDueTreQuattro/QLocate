#ifndef SEARCHRESULTSMODEL_H
#define SEARCHRESULTSMODEL_H

#include <QAbstractTableModel>
#include <QDateTime>
#include <QFileInfo>
#include <QVector>

// Struttura dati per rappresentare un singolo file/elemento trovato
struct FileItem {
    QString name;
    QString path;
    qint64 size {0};
    QDateTime modified;
    QDateTime created;
    QString type;
};

class SearchResultsModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        NameColumn = 0,
        PathColumn,
        SizeColumn,
        ModifiedColumn,
        CreatedColumn,
        TypeColumn,
        ColumnCount
    };

    explicit SearchResultsModel(QObject *parent = nullptr);

    // Metodi obbligatori da sovrascrivere per QAbstractTableModel
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    // Metodi per la gestione dei dati
    void setItems(const QVector<FileItem> &items);
    void clear();

private:
    QVector<FileItem> m_items;
};

#endif // SEARCHRESULTSMODEL_H