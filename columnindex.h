#ifndef COLUMNINDEX_H
#define COLUMNINDEX_H

#include <QList>
#include <QString>
#include <QStringList>

namespace ColumnIndex
{
enum Value
{
    Filename = 0,
    Ext,
    Path,
    FileSize,
    LastModified,
    Created,
    Type,
    ColumnCount
};

// Array dei nomi delle intestazioni (deve corrispondere esattamente all'ordine dell'enum)
static const QStringList Headers = {
    "File name",
    "Extension",
    "Path",
    "Size",
    "Last modified",
    "Created",
    "Type"
};

// Larghezze predefinite delle colonne in pixel
static const QList<int> DefaultWidths = {
    200, // Filename
    60,  // Ext
    350, // Path
    90,  // FileSize
    130, // LastModified
    130, // Created
    100  // Type
};

// Funzione helper per recuperare il nome dell'intestazione in modo sicuro
inline QString headerName(int index)
{
    if (index >= 0 && index < Headers.size()) {
        return Headers.at(index);
    }
    return QString("Unknown(%1)").arg(index);
}

// Funzione helper per recuperare la larghezza predefinita in modo sicuro
inline int defaultWidth(int index)
{
    if (index >= 0 && index < DefaultWidths.size()) {
        return DefaultWidths.at(index);
    }
    return 100; // Valore di fallback se l'indice non è valido
}

} // namespace ColumnIndex

#endif // COLUMNINDEX_H