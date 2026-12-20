#include "filemetadataworker.h"

#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>

FileMetadataWorker::FileMetadataWorker(QObject *parent)
    : QObject(parent)
{
}

void FileMetadataWorker::setActiveSearchId(quint64 id)
{
    m_activeSearchId.store(id, std::memory_order_relaxed);
}

void FileMetadataWorker::processBatch(quint64 searchId, const QStringList &paths)
{
    // 1. Controllo subito in ingresso
    if (searchId != m_activeSearchId.load(std::memory_order_relaxed))
        return;
    if (searchId != m_countedSearchId)
    {
        m_countedSearchId = searchId;
        m_itemCount = 0;
    }
    QVector<FileItem> items;
    items.reserve(paths.size());
    for (const QString &path : paths)
    {
        if (searchId != m_activeSearchId.load(std::memory_order_relaxed))
            return; // cancelled or superseded
        FileItem item;
        if (buildFileItem(path, item))
            items.append(item);
    }
    // 2. Emetti solo se ci sono elementi e la ricerca è ancora attiva
    if (!items.isEmpty() && searchId == m_activeSearchId.load(std::memory_order_relaxed))
    {
        m_itemCount += items.size();
        emit batchReady(searchId, items);
    }
}

void FileMetadataWorker::finishSearch(quint64 searchId)
{
    if (searchId != m_activeSearchId.load(std::memory_order_relaxed))
        return;
    // No batch at all means zero results
    const int total = (searchId == m_countedSearchId) ? m_itemCount : 0;
    emit searchFinished(searchId, total);
}
// void FileMetadataWorker::finishSearch(quint64 searchId)
// {
// if (m_activeSearchId.load(std::memory_order_relaxed) == searchId)
// emit searchFinished(searchId);
// }

bool FileMetadataWorker::buildFileItem(const QString &filePath, FileItem &item)
{
    const QFileInfo fileInfo(filePath);
    if (!fileInfo.exists())
    {
        qDebug() << "File not found or inaccessible:" << filePath;
        return false; // the plocate database may be out of date
    }
    // FileItem item;
    item.name = fileInfo.fileName();
    item.path = fileInfo.absolutePath();
    item.size = fileInfo.size();
    item.modified = fileInfo.lastModified();
    // Call birthTime() once only: many filesystems do not provide it
    const QDateTime birth = fileInfo.birthTime();
    item.created = birth.isValid() ? birth : fileInfo.metadataChangeTime();
    item.extension = fileInfo.suffix().toLower();
    if (fileInfo.isDir())
    {
        item.type = QStringLiteral("Directory");
        item.isDirectory = true;
    }
    else
    {
        item.type = fileTypeDescription(item.name, item.extension);
    }
    return true;
}

QString FileMetadataWorker::fileTypeDescription(const QString &fileName, const QString &extension)
{
    /*
    // "a.tar.gz" and "a.gz" are different types, so they need different keys
    QString cacheKey = extension;
    if (fileName.contains(QLatin1String(".tar."), Qt::CaseInsensitive))
        cacheKey.prepend(QLatin1String("tar."));
    */
    // Files without extension (Makefile, README) depend on the name: no cache
    if (!extension.isEmpty())
    {
        const auto cached = m_typeCache.constFind(extension);
        if (cached != m_typeCache.constEnd())
            return *cached;
    }
    static const QMimeDatabase mimeDb;
    // MatchExtension: the name is enough, no need to read the file
    const QMimeType mime = mimeDb.mimeTypeForFile(fileName, QMimeDatabase::MatchExtension);
    QString description = mime.comment();
    if (description.isEmpty())
    {
        description = extension.isEmpty()
            ? QStringLiteral("File")
            : extension.toUpper() + QStringLiteral(" File");
    }
    if (!extension.isEmpty())
        m_typeCache.insert(extension, description);
    return description;
}