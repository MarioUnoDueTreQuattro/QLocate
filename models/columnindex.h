#ifndef COLUMNINDEX_H
#define COLUMNINDEX_H

#include <QString>

namespace ColumnIndex {
    // Definizione degli indici delle colonne nella QTableView
    enum Column {
        Name = 0,
        Path,
        Type,
        Extension,
        Size,
        Modified,
        Created,
        ColumnCount // Rappresenta il numero totale di colonne
    };

    /**
     * @brief Restituisce il titolo dell'intestazione per la colonna specificata.
     */
    inline QString headerTitle(int column) {
        switch (column) {
        case Name:      return QStringLiteral("Name");
        case Path:      return QStringLiteral("Path");
        case Type:      return QStringLiteral("Type");
        case Extension: return QStringLiteral("Extension");
        case Size:      return QStringLiteral("Size");
        case Modified:  return QStringLiteral("Date Modified");
        case Created:   return QStringLiteral("Date Created");
        default:        return QString();
        }
    }

    /**
     * @brief Restituisce la larghezza predefinita in pixel per ogni colonna.
     */
    inline int defaultWidth(int column) {
        switch (column) {
        case Name:      return 200;
        case Path:      return 300;
        case Type:      return 120;
        case Extension: return 80;
        case Size:      return 100;
        case Modified:  return 140;
        case Created:   return 140;
        default:        return 100;
        }
    }
}

#endif // COLUMNINDEX_H