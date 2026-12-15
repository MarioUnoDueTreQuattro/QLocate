#include "locaterunner.h"

#include <QDebug>

LocateRunner::LocateRunner(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
    , m_resultCount(0)
{
    // Connect QProcess signals to internal slots
    connect(m_process, &QProcess::readyReadStandardOutput,
        this, &LocateRunner::onReadyReadStandardOutput);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, &LocateRunner::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred,
        this, &LocateRunner::onProcessError);
}

LocateRunner::~LocateRunner()
{
    cancelSearch();
}

bool LocateRunner::passesPathFilter(const QString &path) const
{
    if (m_filterPattern.isEmpty())
    {
        return true; // Nessun filtro attivo, passa sempre
    }
    bool containsPattern = path.contains(m_filterPattern, Qt::CaseInsensitive);
    // Se m_invertMatch è true (grep -v), teniamo solo ciò che NON contiene il pattern
    if (m_invertMatch)
    {
        return !containsPattern;
    }
    // Altrimenti teniamo solo ciò che CONTIENE il pattern
    return containsPattern;
}

void LocateRunner::startSearch(const QString &pattern, bool ignoreCase, bool basenameOnly)
{
    // Terminate any running search before launching a new one
    cancelSearch();
    // Reset buffer and counter for the new search execution
    m_buffer.clear();
    m_resultCount = 0;
    // Split input query into separate terms to support multi-word AND search
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    const QStringList terms = pattern.split(QLatin1Char(' '), Qt::SkipEmptyParts);
#else
    const QStringList terms = pattern.split(QLatin1Char(' '), QString::SkipEmptyParts);
#endif
    if (terms.isEmpty())
    {
        return;
    }
    QStringList arguments;
    // Add case-insensitive flag if requested
    if (basenameOnly)
    {
        arguments << QStringLiteral("-b");
    }
    if (ignoreCase)
    {
        arguments << QStringLiteral("-i");
    }
    // Append terms as separate positional arguments
    arguments << terms;
    m_timer.start();
    emit stateChanged(true);
    // Execute locate binary
    m_process->start(QStringLiteral("locate"), arguments);
}

void LocateRunner::cancelSearch()
{
    if (m_process->state() != QProcess::NotRunning)
    {
        m_process->kill();
        m_process->waitForFinished(500);
    }
}

bool LocateRunner::isRunning() const
{
    return m_process->state() != QProcess::NotRunning;
}
/*
void LocateRunner::onReadyReadStandardOutput()
{
    // Read available raw bytes from process stdout into buffer
    m_buffer.append(m_process->readAllStandardOutput());
    // Extract newline-terminated paths
    int lineEndIndex = -1;
    while ((lineEndIndex = m_buffer.indexOf('\n')) != -1)
    {
        const QByteArray lineData = m_buffer.left(lineEndIndex);
        m_buffer.remove(0, lineEndIndex + 1);
        const QString path = QString::fromUtf8(lineData).trimmed();
        // Applicazione del filtro prima di emettere il risultato
        if (!path.isEmpty() && passesPathFilter(path))
        {
            m_resultCount++;
            emit resultFound(path);
        }
    }
}
*/
void LocateRunner::onReadyReadStandardOutput()
{
    m_buffer.append(m_process->readAllStandardOutput());
    int start = 0;
    int lineEndIndex = -1;
    while ((lineEndIndex = m_buffer.indexOf('\n', start)) != -1)
    {
        const int len = lineEndIndex - start;
        // Decodifica direttamente dalla slice del buffer senza allocare un QByteArray temporaneo
        const QString path = QString::fromUtf8(m_buffer.constData() + start, len).trimmed();
        start = lineEndIndex + 1;
        if (!path.isEmpty() && passesPathFilter(path))
        {
            m_resultCount++;
            emit resultFound(path);
        }
    }
    // Pulisci il buffer UNA SOLA VOLTA fuori dal ciclo
    if (start > 0)
    {
        if (start >= m_buffer.size())
            m_buffer.clear(); // O(1), nessuna copia
        else
            m_buffer.remove(0, start); // Sposta solo l'ultima riga incompleta
    }
}

void LocateRunner::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    Q_UNUSED(exitCode);
    Q_UNUSED(exitStatus);
    // Process remaining trailing data in buffer if no final newline was emitted
    if (!m_buffer.isEmpty())
    {
        const QString path = QString::fromUtf8(m_buffer).trimmed();
        // Applicazione del filtro sull'eventuale ultimo segmento rimasto
        if (!path.isEmpty() && passesPathFilter(path))
        {
            m_resultCount++;
            emit resultFound(path);
        }
        m_buffer.clear();
    }
    const qint64 elapsed = m_timer.elapsed();
    emit stateChanged(false);
    emit searchFinished(m_resultCount, elapsed);
}

void LocateRunner::onProcessError(QProcess::ProcessError error)
{
    // Ignore crash status when intentionally killing the process
    if (error == QProcess::Crashed && !isRunning())
    {
        return;
    }
    QString errorMessage;
    switch (error)
    {
        case QProcess::FailedToStart:
            errorMessage = tr("Failed to start 'locate'. Please check if plocate is installed.");
            break;
        case QProcess::Crashed:
            errorMessage = tr("The 'locate' process crashed unexpectedly.");
            break;
        default:
            errorMessage = tr("An unknown error occurred while running locate.");
            break;
    }
    emit stateChanged(false);
    emit errorOccurred(errorMessage);
}