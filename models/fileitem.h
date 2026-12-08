#ifndef FILEITEM_H
#define FILEITEM_H

#include <QString>
#include <QDateTime>

/**
 * @brief La struttura FileItem rappresenta un singolo risultato di ricerca.
 * Contiene tutti i metadati estratti per ogni file trovato.
 */
struct FileItem
{
    QString name;        // Nome del file (es. "documento.pdf")
    QString path;        // Percorso della cartella madre (es. "/home/andrea/Documenti")
    QString type;        // Descrizione leggibile del tipo (es. "Documento PDF")
    QString extension;   // Estensione del file in minuscolo (es. "pdf")
    qint64 size = 0;    // Dimensione del file in byte
    QDateTime modified;  // Data e ora di ultima modifica
    QDateTime created;   // Data e ora di creazione/cambio metadati
    bool isDirectory = false;
};

#endif // FILEITEM_H