#include "locaterunner.h"

// #include <QDebug>

static const int PathsPerBatch = 500;

LocateRunner::LocateRunner(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
    /*, m_resultCount(0)*/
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
        return true; // No filter active: everything passes
    }
    bool containsPattern = path.contains(m_filterPattern, Qt::CaseInsensitive);
    // Inverted mode (like grep -v): keep only paths NOT containing the pattern
    if (m_invertMatch)
    {
        return !containsPattern;
    }
    // else keep only paths containing the pattern
    return containsPattern;
}

void LocateRunner::startSearch(quint64 searchId, const QString &pattern,
    bool ignoreCase, bool basenameOnly)
{
    cancelSearch(); // the old process must be gone before changing the id
    m_searchId = searchId;
    m_cancelled = false;
    QStringList arguments;
    if (basenameOnly)
        arguments << QStringLiteral("-b");
    if (ignoreCase)
        arguments << QStringLiteral("-i");
    arguments << pattern.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    m_process->start(QStringLiteral("locate"), arguments);
}

void LocateRunner::cancelSearch()
{
    if (m_process->state() != QProcess::NotRunning)
    {
        m_cancelled = true; // checked by the slots run inside waitForFinished()
        m_process->kill();
        m_process->waitForFinished(500);
    }
    m_buffer.clear();
}

void LocateRunner::appendPath(const QString &path, QStringList &batch)
{
    if (path.isEmpty() || !passesPathFilter(path))
        return;
    batch.append(path);
    if (batch.size() >= PathsPerBatch)
    {
        emit resultsReady(m_searchId, batch);
        batch.clear();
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
    if (m_cancelled)
        return;
    m_buffer.append(m_process->readAllStandardOutput());
    QStringList batch;
    int start = 0;
    int lineEndIndex = -1;
    while ((lineEndIndex = m_buffer.indexOf('\n', start)) != -1)
    {
        // No trimmed(): file names may legally end with a space
        appendPath(QString::fromUtf8(m_buffer.constData() + start, lineEndIndex - start), batch);
        start = lineEndIndex + 1;
    }
    if (start > 0) m_buffer.remove(0, start);
    if (!batch.isEmpty())
        emit resultsReady(m_searchId, batch);
}

void LocateRunner::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    Q_UNUSED(exitCode);
    if (m_cancelled || exitStatus == QProcess::CrashExit)
    {
        m_buffer.clear();
        return;
    }
    onReadyReadStandardOutput(); // drain what is still pending
    // Last line without a trailing newline
    QStringList batch;
    if (!m_buffer.isEmpty()) appendPath(QString::fromUtf8(m_buffer), batch);
    m_buffer.clear();
    if (!batch.isEmpty())
        emit resultsReady(m_searchId, batch);
    emit outputFinished(m_searchId);
}

void LocateRunner::onProcessError(QProcess::ProcessError error)
{
    if (m_cancelled)
        return;
    if (error == QProcess::FailedToStart)
        emit errorOccurred(tr("Failed to start 'locate'. Please check if plocate is installed."));
    else if (error == QProcess::Crashed)
        emit errorOccurred(tr("The 'locate' process crashed unexpectedly."));
    else emit errorOccurred(tr("An unknown error occurred while running locate."));
}