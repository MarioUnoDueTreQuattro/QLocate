#ifndef LOCATERUNNER_H
#define LOCATERUNNER_H

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QStringList>

/**
 * @brief La classe LocateRunner gestisce l'esecuzione asincrona di plocate.
 *
 * Legge lo standard output di plocate in tempo reale tramite streaming
 * senza bloccare l'interfaccia utente (UI Thread).
 */
class LocateRunner : public QObject
{
    Q_OBJECT

public:
    explicit LocateRunner(QObject *parent = nullptr);
    ~LocateRunner() override;

    /**
     * @brief Avvia la ricerca di un pattern.
     * @param pattern Il testo da cercare (es. "*.cpp" o "documento").
     * @param ignoreCase Se true, aggiunge il flag -i a plocate.
     */
    void startSearch(quint64 searchId, const QString &pattern,
        bool ignoreCase = true, bool basenameOnly = false);

    /**
     * @brief Annulla la ricerca in corso, se presente.
     */
    void cancelSearch();

    /**
     * @brief Verifica se c'è una ricerca attualmente attiva.
     */
    bool isRunning() const;
    void setPathFilter(const QString &pattern, bool invertMatch)
    {
        m_filterPattern = pattern.trimmed();
        m_invertMatch = invertMatch;
    }
signals:
    /// Emesso ogni volta che viene estratto un nuovo percorso completo.
    //void resultFound(const QString &filePath);

    /// Emesso quando la ricerca è completata con successo.
    //void searchFinished(int totalResults, qint64 elapsedTimeMs);

    /// Emesso in caso di errori durante l'esecuzione del processo.
    void errorOccurred(const QString &errorMessage);

    /// Emesso quando lo stato del processo cambia (es. da fermo a in esecuzione).
    //void stateChanged(bool isRunning);
    void resultsReady(quint64 searchId, const QStringList &paths);
    void outputFinished(quint64 searchId);
private slots:
    void onReadyReadStandardOutput();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onProcessError(QProcess::ProcessError error);

private:
    void appendPath(const QString &path, QStringList &batch);
    QProcess *m_process{nullptr};
    QByteArray m_buffer;         // Buffer per gestire righe parziali
    //QElapsedTimer m_timer;       // Per misurare i millisecondi impiegati
    //int m_resultCount{0};        // Contatore dei risultati
    QString m_filterPattern;
    bool m_invertMatch{false};
    bool passesPathFilter(const QString &path) const;

    bool m_cancelled{false};
    quint64 m_searchId{0};
};

#endif // LOCATERUNNER_H