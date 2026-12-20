#ifndef FILEMETADATAWORKER_H
#define FILEMETADATAWORKER_H

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <atomic>
#include "fileitem.h"

class FileMetadataWorker : public QObject
{
    Q_OBJECT

public:
    explicit FileMetadataWorker(QObject *parent = nullptr);

    void setActiveSearchId(quint64 id);

public slots:
    void processBatch(quint64 searchId, const QStringList &paths);
    void finishSearch(quint64 searchId);

signals:
    void batchReady(quint64 searchId, const QVector<FileItem> &items);
    void searchFinished(quint64 searchId, int totalResults);

private:
    bool buildFileItem(const QString &path, FileItem &item);
    QString fileTypeDescription(const QString &fileName, const QString &extension);
    std::atomic<quint64> m_activeSearchId{0};
    quint64 m_countedSearchId{0};
    int m_itemCount{0};
    QHash<QString, QString> m_typeCache; // used by the worker thread only
};

#endif // FILEMETADATAWORKER_H