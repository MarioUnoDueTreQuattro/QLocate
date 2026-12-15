#include "searchresultsmodel.h"
#include <QDateTime>
#include <QIcon>
#include <QMimeDatabase>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QDir>
#include <QHash>
#include <QUrl>
#include <QMimeData>
#include <QSet>
#include "columnindex.h"

static QString formatDateTimeFast(const QDateTime &dt)
{
    if (!dt.isValid())
        return QString();

    // Qt::ISODate usa un fast-path interno senza parsare stringhe di formato
    QString s = dt.toString(Qt::ISODate);
    if (s.size() >= 11 && s.at(10) == QLatin1Char('T'))
        s[10] = QLatin1Char(' '); // Mutazione in-place (nessuna copia/allocazione)
    return s;
}

static QString formatFileSize(qint64 bytes)
{
    if (bytes <= 0)
        return QStringLiteral("0 B");

    static constexpr qint64 KB = 1024;
    static constexpr qint64 MB = KB * 1024;
    static constexpr qint64 GB = MB * 1024;
    static constexpr qint64 TB = GB * 1024;

    if (bytes < KB)
        return QString::number(bytes) + QStringLiteral(" B");

    double value;
    QString unit; // QStringLiteral condivide i dati statici senza allocare nello heap
    if (bytes < MB) {
        value = static_cast<double>(bytes) / KB;
        unit = QStringLiteral(" KB");
    } else if (bytes < GB) {
        value = static_cast<double>(bytes) / MB;
        unit = QStringLiteral(" MB");
    } else if (bytes < TB) {
        value = static_cast<double>(bytes) / GB;
        unit = QStringLiteral(" GB");
    } else {
        value = static_cast<double>(bytes) / TB;
        unit = QStringLiteral(" TB");
    }

    return QString::number(value, 'f', 2) + unit;
}
/*
static QString formatFileSize(qint64 bytes)
{
    if (bytes <= 0)
    {
        return QStringLiteral("0 B");
    }
    const double bytesD = static_cast<double>(bytes);
    const double KB = 1024.0;
    const double MB = KB * 1024.0;
    const double GB = MB * 1024.0;
    const double TB = GB * 1024.0;
    if (bytesD < KB)
    {
        return QString::number(bytes) + QStringLiteral(" B");
    }
    if (bytesD < MB)
    {
        return QString::number(bytesD / KB, 'f', 2) + QStringLiteral(" KB");
    }
    if (bytesD < GB)
    {
        return QString::number(bytesD / MB, 'f', 2) + QStringLiteral(" MB");
    }
    if (bytesD < TB)
    {
        return QString::number(bytesD / GB, 'f', 2) + QStringLiteral(" GB");
    }
    return QString::number(bytesD / TB, 'f', 2) + QStringLiteral(" TB");
}
*/
SearchResultsModel::SearchResultsModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int SearchResultsModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_items.size();
}

int SearchResultsModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return ColumnIndex::ColumnCount;
}

QVariant SearchResultsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return QVariant();

    const FileItem &item = m_items.at(index.row());

    switch (role)
    {
    // -------------------------------------------------------------------
    // 1. TESTO DA MOSTRARE NELLA VISTA (più frequente)
    // -------------------------------------------------------------------
    case Qt::DisplayRole:
        switch (index.column())
        {
        case ColumnIndex::Name:      return item.name;
        case ColumnIndex::Path:      return item.path;
        case ColumnIndex::Type:      return item.type;
        case ColumnIndex::Extension: return item.extension;
        case ColumnIndex::Size:      return formatFileSize(item.size);
        case ColumnIndex::Modified:  return formatDateTimeFast(item.modified);
        case ColumnIndex::Created:   return formatDateTimeFast(item.created);
        default:                     return QVariant();
        }

    // -------------------------------------------------------------------
    // 2. GESTIONE ICONE
    // -------------------------------------------------------------------
    case Qt::DecorationRole:
    {
        if (index.column() != ColumnIndex::Name)
            return QVariant();

        const bool isDirectory = item.isDirectory;

        // Zero allocazioni heap: usa QStringLiteral o copia ref-counted di item.extension (già lowercase)
        const QString cacheKey = isDirectory
                                     ? QStringLiteral("__dir__")
                                     : (item.extension.isEmpty()
                                            ? QStringLiteral("__file_no_ext__")
                                            : item.extension);

        // Singolo lookup nella hash table
        if (auto it = m_iconCache.constFind(cacheKey); it != m_iconCache.constEnd())
            return *it;

        QIcon icon;
        if (isDirectory)
        {
            icon = QIcon::fromTheme(QStringLiteral("folder"));
        }
        else
        {
            static const QMimeDatabase mimeDb;
            // MatchExtension guarda solo l'estensione del nome: non serve QDir/fullPath
            const QMimeType mime = mimeDb.mimeTypeForFile(item.name, QMimeDatabase::MatchExtension);
            if (mime.isValid())
                icon = QIcon::fromTheme(mime.iconName());
        }

        if (icon.isNull())
        {
            static QFileIconProvider iconProvider;
            icon = iconProvider.icon(isDirectory ? QFileIconProvider::Folder : QFileIconProvider::File);
        }

        return *m_iconCache.insert(cacheKey, icon);
    }

    // -------------------------------------------------------------------
    // 3. ALLINEAMENTO DEL TESTO
    // -------------------------------------------------------------------
    case Qt::TextAlignmentRole:
    {
        static const QVariant alignRight(static_cast<int>(Qt::AlignRight | Qt::AlignVCenter));
        static const QVariant alignLeft(static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter));
        return (index.column() == ColumnIndex::Size) ? alignRight : alignLeft;
    }

    // -------------------------------------------------------------------
    // 4. DATI GREZZI PER ORDINAMENTO / DELEGATE
    // -------------------------------------------------------------------
    case Qt::UserRole:
    case Qt::EditRole:
        switch (index.column())
        {
        case ColumnIndex::Name:     return item.name;
        case ColumnIndex::Path:     return item.path;
        case ColumnIndex::Size:     return static_cast<qint64>(item.size);
        case ColumnIndex::Modified: return item.modified;
        case ColumnIndex::Created:  return item.created;
        default:                    return QVariant();
        }

    // -------------------------------------------------------------------
    // 5. RUOLI CUSTOM
    // -------------------------------------------------------------------
    case FullPathRole:
        if (item.path.endsWith(QLatin1Char('/')))
            return item.path + item.name;
        return item.path + QLatin1Char('/') + item.name;

    case RawSizeRole:
        if (index.column() == ColumnIndex::Size)
            return static_cast<qint64>(item.size);
        return QVariant();

    case IsDirectoryRole:
        return item.isDirectory;

    default:
        return QVariant();
    }
}
/*
QVariant SearchResultsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size())
        return QVariant();
    const FileItem &item = m_items.at(index.row());
    // -------------------------------------------------------------------
    // 1. GESTIONE ICONE (Qt::DecorationRole)
    // -------------------------------------------------------------------
    if (role == Qt::DecorationRole && index.column() == ColumnIndex::Name)
    {
        // Se item contiene già il tipo/flag cartella, usalo per evitare l'I/O di QFileInfo
        //const bool isDirectory = (item.type == QStringLiteral("Directory"));
        const bool isDirectory = item.isDirectory;
        // Estraiamo l'estensione o usiamo il tag cartella per la chiave di cache
        QString cacheKey;
        if (isDirectory)
            cacheKey = QStringLiteral("__dir__");
        else if (item.extension.isEmpty())
            cacheKey = QStringLiteral("__file_no_ext__");
        else
        {
            cacheKey = item.extension.toLower();
            if (cacheKey.isEmpty())
            {
                // Fallback se l'estensione non è separata nel model: usiamo QFileInfo
                cacheKey = QFileInfo(item.name).suffix().toLower();
                if (cacheKey.isEmpty())
                {
                    cacheKey = QStringLiteral("__file_no_ext__");
                }
            }
        }
        // Popoliamo la cache membro se l'icona non è ancora presente
        if (!m_iconCache.contains(cacheKey))
        {
            QIcon icon;
            if (isDirectory)
            {
                icon = QIcon::fromTheme(QStringLiteral("folder"));
            }
            else
            {
                const QString fullPath = QDir(item.path).filePath(item.name);
                static const QMimeDatabase mimeDb;
                QMimeType mime = mimeDb.mimeTypeForFile(fullPath, QMimeDatabase::MatchExtension);
                if (mime.isValid())
                {
                    icon = QIcon::fromTheme(mime.iconName());
                }
            }
            if (icon.isNull())
            {
                static QFileIconProvider iconProvider;
                icon = iconProvider.icon(isDirectory ? QFileIconProvider::Folder : QFileIconProvider::File);
            }
            m_iconCache.insert(cacheKey, icon);
        }
        return m_iconCache.value(cacheKey);
    }
    if (role == FullPathRole)
    {
        // Avoid a double slash when the directory is the root
        if (item.path.endsWith(QLatin1Char('/')))
            return item.path + item.name;
        return item.path + QLatin1Char('/') + item.name;
    }
    if (role == RawSizeRole) {
        if (index.column() == ColumnIndex::Size)
            return static_cast<qint64>(item.size);
        return QVariant();
    }
    if (role == IsDirectoryRole) return item.isDirectory;
    //return (item.type == QStringLiteral("Directory"));
    // -------------------------------------------------------------------
    // 2. TESTO DA MOSTRARE NELLA VISTA (Qt::DisplayRole)
    // -------------------------------------------------------------------
    if (role == Qt::DisplayRole)
    {
        switch (index.column())
        {
            case ColumnIndex::Name:
                return item.name;
            case ColumnIndex::Path:
                return item.path;
            case ColumnIndex::Type:
                return item.type;
            case ColumnIndex::Extension:
                return item.extension;
            case ColumnIndex::Size:
                return formatFileSize(item.size);
            //return QString();
            case ColumnIndex::Modified:
                return item.modified.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss"));
            case ColumnIndex::Created:
                return item.created.toString(QStringLiteral("yyyy-MM-dd hh:mm:ss"));
            default:
                return QVariant();
        }
    }
    // -------------------------------------------------------------------
    // 3. DATI GREZZI PER ORDINAMENTO / DELEGATE (Qt::UserRole / Qt::EditRole)
    // -------------------------------------------------------------------
    if (role == Qt::UserRole || role == Qt::EditRole)
    {
        switch (index.column())
        {
            case ColumnIndex::Name:
                return item.name;
            case ColumnIndex::Path:
                return item.path;
            case ColumnIndex::Size:
                //return item.size;
                return static_cast<qint64>(item.size);
            case ColumnIndex::Modified:
                return item.modified;
            case ColumnIndex::Created:
                return item.created;
            default:
                return QVariant();
        }
    }
    // -------------------------------------------------------------------
    // 4. ALLINEAMENTO DEL TESTO (Qt::TextAlignmentRole)
    // -------------------------------------------------------------------
    if (role == Qt::TextAlignmentRole)
    {
        if (index.column() == ColumnIndex::Size)
        {
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        }
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
    }
    return QVariant();
}
*/
void SearchResultsModel::clearCache()
{
    m_iconCache.clear();
}

QVariant SearchResultsModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole)
    {
        switch (section)
        {
            case ColumnIndex::Name: return tr("Name");
            case ColumnIndex::Path: return tr("Path");
            case ColumnIndex::Type: return tr("Type");
            case ColumnIndex::Extension: return tr("Extension");
            case ColumnIndex::Size: return tr("Size");
            case ColumnIndex::Modified: return tr("Modified");
            case ColumnIndex::Created: return tr("Created");
            default: return QVariant();
        }
    }
    return QAbstractTableModel::headerData(section, orientation, role);
}

void SearchResultsModel::setItems(const QVector<FileItem> &items)
{
    beginResetModel();
    m_items = items;
    endResetModel();
}

void SearchResultsModel::addItems(const QVector<FileItem> &newItems)
{
    if (newItems.isEmpty())
        return;
    const int startRow = m_items.size();
    const int count = newItems.size();
    // Notifichiamo la view dell'inserimento dell'intero blocco
    beginInsertRows(QModelIndex(), startRow, startRow + count - 1);
    // Inseriamo gli elementi nel contenitore
    m_items.reserve(m_items.size() + count);
    m_items.append(newItems);
    endInsertRows();
}

void SearchResultsModel::addItem(const FileItem &item)
{
    int row = m_items.size();
    beginInsertRows(QModelIndex(), row, row);
    m_items.append(item);
    endInsertRows();
}

bool SearchResultsModel::removeRows(int row, int count, const QModelIndex &parent)
{
    // 1. Controllo di sicurezza sugli indici di riga
    if (row < 0 || count <= 0 || (row + count) > m_items.size())
    {
        return false;
    }
    // 2. Notifica alla GUI che stiamo per rimuovere righe
    // Questo permette a QTableView e QSortFilterProxyModel di prepararsi
    beginRemoveRows(parent, row, row + count - 1);
    // 3. Rimuove effettivamente gli elementi dalla struttura dati interna C++
    m_items.remove(row, count);
    // 4. Notifica alla GUI che la rimozione è completata
    endRemoveRows();
    return true;
}

void SearchResultsModel::clear()
{
    beginResetModel();
    m_items.clear();
    m_iconCache.clear();
    endResetModel();
}

// -------------------------------------------------------------------
// IMPLEMENTAZIONE DRAG & DROP
// -------------------------------------------------------------------

Qt::ItemFlags SearchResultsModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags defaultFlags = QAbstractTableModel::flags(index);
    if (index.isValid())
    {
        // Abilita il trascinamento dell'elemento verso l'esterno
        return defaultFlags | Qt::ItemIsDragEnabled;
    }
    return defaultFlags;
}

QMimeData *SearchResultsModel::mimeData(const QModelIndexList &indexes) const
{
    QMimeData *mimeData = new QMimeData();
    QList<QUrl> urls;
    QSet<int> processedRows;
    for (const QModelIndex &index : indexes)
    {
        if (!index.isValid())
            continue;
        // Trattando la selezione a righe intere, evitiamo duplicati processando ogni riga una sola volta
        const int row = index.row();
        if (processedRows.contains(row))
            continue;
        processedRows.insert(row);
        if (row < m_items.size())
        {
            const FileItem &item = m_items.at(row);
            // Costruzione del percorso assoluto identica a MainWindow::onActionCopyFullPathTriggered
            const QString fullPath = QDir(item.path).filePath(item.name);
            urls.append(QUrl::fromLocalFile(fullPath));
        }
    }
    // Imposta le URL con MIME type "text/uri-list", riconosciuto nativamente da tutti i File Manager
    mimeData->setUrls(urls);
    return mimeData;
}