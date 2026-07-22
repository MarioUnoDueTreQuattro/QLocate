#include "locaterunner.h"
#include <QDebug>

LocateRunner::LocateRunner(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
{
    // Colleghiamo i segnali di QProcess ai nostri slot interni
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

void LocateRunner::startSearch(const QString &pattern, bool ignoreCase)
{
    // Se c'è già una ricerca in corso, la interrompiamo
    cancelSearch();

    if (pattern.trimmed().isEmpty()) {
        return;
    }

    m_buffer.clear();
    m_resultCount = 0;

    // Costruiamo gli argomenti per plocate
    QStringList args;
    if (ignoreCase) {
        args << "-i";
    }
    args << pattern;

    emit stateChanged(true);
    m_timer.start();

    // Avvio del processo plocate
    m_process->start("plocate", args);
}

void LocateRunner::cancelSearch()
{
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(500); // Breve attesa per la terminazione pulita
    }
}

bool LocateRunner::isRunning() const
{
    return m_process->state() != QProcess::NotRunning;
}

void LocateRunner::onReadyReadStandardOutput()
{
    // Accumuliamo i byte appena arrivati dallo stdout nel nostro buffer
    m_buffer.append(m_process->readAllStandardOutput());

    // Cerchiamo le linee complete terminate da '\n'
    int lineEndIndex = -1;
    while ((lineEndIndex = m_buffer.indexOf('\n')) != -1) {
        // Estraiamo la riga fino al carattere '\n'
        QByteArray lineData = m_buffer.left(lineEndIndex);

        // Rimuoviamo la riga elaborata dal buffer (compreso il '\n')
        m_buffer.remove(0, lineEndIndex + 1);

        QString path = QString::fromUtf8(lineData).trimmed();
        if (!path.isEmpty()) {
            m_resultCount++;
            emit resultFound(path);
        }
    }
}

void LocateRunner::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    Q_UNUSED(exitCode);
    Q_UNUSED(exitStatus);

    // Elaboriamo eventuali ultimi byte rimasti nel buffer senza '\n' finale
    if (!m_buffer.isEmpty()) {
        QString path = QString::fromUtf8(m_buffer).trimmed();
        if (!path.isEmpty()) {
            m_resultCount++;
            emit resultFound(path);
        }
        m_buffer.clear();
    }

    qint64 elapsed = m_timer.elapsed();
    emit stateChanged(false);
    emit searchFinished(m_resultCount, elapsed);
}

void LocateRunner::onProcessError(QProcess::ProcessError error)
{
    // Se l'errore è dovuto al kill intenzionale durante la cancellazione, ignoriamo
    if (error == QProcess::Crashed && !isRunning()) {
        return;
    }

    QString msg;
    switch (error) {
    case QProcess::FailedToStart:
        msg = tr("Failed to start 'plocate'. Please check if it is installed on the system.");
        break;
    case QProcess::Crashed:
        msg = tr("The 'plocate' process crashed unexpectedly.");
        break;
    default:
        msg = tr("An unknown error occurred while running plocate.");
        break;
    }

    emit stateChanged(false);
    emit errorOccurred(msg);
}