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
        qDebug() << "Attenzione: Il file non esiste o non è accessibile:" << filePath;
        return false;
    }
    // FileItem item;
    item.name = fileInfo.fileName();
    item.path = fileInfo.absolutePath();
    item.size = fileInfo.size();
    item.modified = fileInfo.lastModified();
    // Evita di costruire QDateTime due volte chiamando birthTime() una sola volta
    const QDateTime birth = fileInfo.birthTime();
    item.created = birth.isValid() ? birth : fileInfo.metadataChangeTime();
    item.extension = fileInfo.suffix().toLower();
    if (fileInfo.isDir())
    {
        item.type = QStringLiteral("Directory");
        item.isDirectory = true;
    }
    else if (!item.extension.isEmpty())
    {
        // Cerca prima nella cache delle estensioni
        auto it = m_typeCache.constFind(item.extension);
        if (it != m_typeCache.constEnd())
        {
            item.type = *it; // Copia istantanea (Copy-On-Write, zero allocazioni)
        }
        else
        {
            static const QMimeDatabase mimeDb;
            // Passiamo item.name invece di filePath: con MatchExtension il path non serve
            const QMimeType mime = mimeDb.mimeTypeForFile(item.name, QMimeDatabase::MatchExtension);
            const QString comment = mime.isValid() ? mime.comment() : QString();
            const QString typeStr = !comment.isEmpty()
                ? comment
                : (item.extension.toUpper() + QStringLiteral(" File"));
            m_typeCache.insert(item.extension, typeStr);
            item.type = typeStr;
        }
    }
    else
    {
        // File senza estensione (es. Makefile, README, eseguibili)
        static const QMimeDatabase mimeDb;
        const QMimeType mime = mimeDb.mimeTypeForFile(item.name, QMimeDatabase::MatchExtension);
        const QString comment = mime.isValid() ? mime.comment() : QString();
        item.type = !comment.isEmpty() ? comment : QStringLiteral("File");
    }
    // Accumula il risultato invece di fare l'inserimento diretto nel modello
    // m_pendingResults.append(item);
    return true;
}