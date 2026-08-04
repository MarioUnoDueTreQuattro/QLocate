#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "columnindex.h"
#include "fileitemdelegate.h"
#include "locaterunner.h"
#include "searchproxymodel.h"
#include "searchresultsmodel.h"

#include <QMimeDatabase>
#include <QCloseEvent>
#include <QFileInfo>
#include <QHeaderView>
#include <QSettings>
#include <QProcess>
#include <QPointer>
#include <QClipboard>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_resultsModel(new SearchResultsModel(this))
    , m_proxyModel(new SearchProxyModel(this))
    , m_delegate(new FileItemDelegate(this))
    , m_locateRunner(new LocateRunner(this))
{
    ui->setupUi(this);
    setupTableView();
    setupConnections();
    loadSettings();
    connect(ui->resultsTableView, &QTableView::customContextMenuRequested, this, &MainWindow::onTableViewContextMenuRequested);
    ui->statusbar->showMessage(tr("Ready"));
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveSettings();
    QMainWindow::closeEvent(event);
}

void MainWindow::setupTableView()
{
    m_proxyModel->setSourceModel(m_resultsModel);
    ui->resultsTableView->setModel(m_proxyModel);
    ui->resultsTableView->setItemDelegate(m_delegate);
    ui->resultsTableView->setSortingEnabled(true);
    for (int i = 0; i < ColumnIndex::ColumnCount; ++i)
    {
        ui->resultsTableView->setColumnWidth(i, ColumnIndex::defaultWidth(i));
    }
}

void MainWindow::setupConnections()
{
    // Pressione del pulsante "Cerca" o invio nella barra di testo
    connect(ui->btnSearch, &QPushButton::clicked, this, &MainWindow::onSearchRequested);
    connect(ui->lineEditSearch, &QLineEdit::returnPressed, this, &MainWindow::onSearchRequested);
    // Segnali emessi da LocateRunner
    connect(m_locateRunner, &LocateRunner::resultFound, this, &MainWindow::onResultFound);
    connect(m_locateRunner, &LocateRunner::searchFinished, this, &MainWindow::onSearchFinished);
    connect(m_locateRunner, &LocateRunner::errorOccurred, this, &MainWindow::onErrorOccurred);
    connect(m_locateRunner, &LocateRunner::stateChanged, this, &MainWindow::onSearchStateChanged);
}

void MainWindow::onSearchRequested()
{
    QString pattern = ui->lineEditSearch->text().trimmed();
    if (pattern.isEmpty())
    {
        return;
    }
    // Puliamo i risultati precedenti
    m_resultsModel->clear();
    // Avviamo la ricerca tramite LocateRunner (case insensitive per default)
    m_locateRunner->startSearch(pattern, true);
}

#include <QDebug> // Utility per stampare messaggi di controllo in console

void MainWindow::onResultFound(const QString &filePath)
{
    // Rimuoviamo eventuali spazi o caratteri di a capo (\n) alla fine della stringa
    QString cleanPath = filePath.trimmed();
    QFileInfo fileInfo(cleanPath);
    // Se il file non esiste o il percorso non è valido, logghiamo un avviso
    if (!fileInfo.exists())
    {
        qDebug() << "Attenzione: Il file non esiste o non è accessibile:" << cleanPath;
    }
    FileItem item;
    item.name = fileInfo.fileName();
    item.path = fileInfo.absolutePath();
    item.size = fileInfo.size(); // Estrae la dimensione reale in byte
    item.modified = fileInfo.lastModified();
    item.created = fileInfo.birthTime().isValid() ? fileInfo.birthTime() : fileInfo.metadataChangeTime();
    item.extension = fileInfo.suffix().toLower();
    if (fileInfo.isDir())
    {
        item.type = tr("Folder");
    }
    else
    {
        item.type = item.extension.isEmpty() ? tr("File") : item.extension.toUpper();
    }
    m_resultsModel->addItem(item);
}

void MainWindow::onSearchFinished(int totalResults, qint64 elapsedTimeMs)
{
    QString statusMessage = tr("Search completed: %1 items found in %2 ms")
        .arg(totalResults)
        .arg(elapsedTimeMs);
    ui->statusbar->showMessage(statusMessage);
}

void MainWindow::onErrorOccurred(const QString &errorMessage)
{
    ui->statusbar->showMessage(errorMessage);
}

void MainWindow::onSearchStateChanged(bool isRunning)
{
    if (isRunning)
    {
        ui->btnSearch->setText(tr("Searching..."));
        ui->btnSearch->setEnabled(false);
        ui->statusbar->showMessage(tr("Searching..."));
    }
    else
    {
        ui->btnSearch->setText(tr("Search"));
        ui->btnSearch->setEnabled(true);
    }
}

void MainWindow::loadSettings()
{
    QSettings settings;
    if (settings.contains("Geometry"))
    {
        restoreGeometry(settings.value("Geometry").toByteArray());
    }
    if (settings.contains("WindowState"))
    {
        restoreState(settings.value("WindowState").toByteArray());
    }
    QHeaderView *header = ui->resultsTableView->horizontalHeader();
    if (header && settings.contains("ColumnState"))
    {
        header->restoreState(settings.value("ColumnState").toByteArray());
    }
}

void MainWindow::saveSettings()
{
    QSettings settings;
    settings.setValue("Geometry", saveGeometry());
    settings.setValue("WindowState", saveState());
    QHeaderView *header = ui->resultsTableView->horizontalHeader();
    if (header)
    {
        settings.setValue("ColumnState", header->saveState());
    }
}

void MainWindow::onTableViewContextMenuRequested(const QPoint &pos)
{
    // Map the click position to the specific cell index
        QModelIndex index = ui->resultsTableView->indexAt(pos);

        // Create the context menu
        QMenu contextMenu(this);

        // Create menu actions
        QAction *copyAction = new QAction(QStringLiteral("Copy Cell Content"), &contextMenu);
        QAction *deleteAction = new QAction(QStringLiteral("Delete Row"), &contextMenu);

        // Disable actions if right-click happened on empty space inside the table
        if (!index.isValid()) {
            copyAction->setEnabled(false);
            deleteAction->setEnabled(false);
        }

        // Connect action signals directly to member slots
        connect(copyAction, &QAction::triggered, this, &MainWindow::onActionCopyTriggered);
        connect(deleteAction, &QAction::triggered, this, &MainWindow::onActionDeleteRowTriggered);

        // Populate menu
        contextMenu.addAction(copyAction);
        contextMenu.addSeparator();
        contextMenu.addAction(deleteAction);

        // Display the menu at the global screen position of the mouse cursor
        contextMenu.exec(ui->resultsTableView->viewport()->mapToGlobal(pos));
}

void MainWindow::onActionCopyTriggered()
{
    // Get currently selected index
    QModelIndex currentIndex = ui->resultsTableView->currentIndex();
    if (currentIndex.isValid()) {
        QString text = currentIndex.data().toString();
        qDebug() << "Copying to clipboard:" << text;
        QApplication::clipboard()->setText(text);
    }
}

void MainWindow::onActionDeleteRowTriggered()
{
    QModelIndex currentIndex = ui->resultsTableView->currentIndex();
    if (currentIndex.isValid()) {
        int row = currentIndex.row();
        //ui->tableView->model()->removeRow(row);
        qDebug() << "Removed row:" << row;
    }
}

void MainWindow::on_actionExit_triggered()
{
    qApp->exit();
}


void MainWindow::on_actionAbout_Qt_triggered()
{
    qApp->aboutQt();
}


void MainWindow::on_actionUpdate_database_triggered()
{
    auto *process = new QProcess(this);
    const QString program = QStringLiteral("pkexec");
    const QStringList arguments = { QStringLiteral("updatedb") };
    // Use QPointer inside lambdas to ensure memory safety if 'process' is deleted elsewhere
    QPointer<QProcess> safeProcess(process);
    // Handle normal process completion
    QObject::connect(process, &QProcess::finished, this, [this, safeProcess](int exitCode, QProcess::ExitStatus exitStatus)
    {
        if (!safeProcess) return;
        if (exitStatus == QProcess::NormalExit && exitCode == 0)
        {
            qInfo() << "File database updated successfully.";
            ui->statusbar->showMessage("Database updated successfully.");
        }
        else
        {
            qWarning() << "Failed to update database. Exit code:" << exitCode
                << "Exit status:" << exitStatus;
        }
        safeProcess->deleteLater();
    });
    // Handle execution errors (e.g., pkexec not installed or process crashed)
    QObject::connect(process, &QProcess::errorOccurred, this, [safeProcess](QProcess::ProcessError error)
    {
        if (!safeProcess) return;
        qCritical() << "QProcess error occurred:" << error;
        safeProcess->deleteLater();
    });
    // Start execution asynchronously
    process->start(program, arguments);
    ui->statusbar->showMessage("Database update started...");
}