#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "ToolTipBlocker.h"
#include "about.h"
#include "columnindex.h"
#include "combohistoryfilter.h"
#include "csvexporter.h"
#include "fileitemdelegate.h"
#include "filemetadataworker.h"
#include "historyeditordialog.h"
#include "locaterunner.h"
#include "searchproxymodel.h"
#include "searchresultsmodel.h"
#include "settings_dialog.h"
#include <KFileItem>
#include <KFileItemListProperties>
#include <KJob>
#include <KPropertiesDialog>
#include <KTerminalLauncherJob>
#include <QClipboard>
#include <QCloseEvent>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QIcon>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QPixmap>
#include <QPointer>
#include <QProcess>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QTransform>
#include <QUrl>
#include <algorithm>

static QStringList normalizedHistory(const QStringList &in, int maxItems)
{
    QStringList out;
    out.reserve(in.size());
    for (const QString &s : in)
    {
        const QString t = s.trimmed();
        if (t.isEmpty()) continue;
        bool dup = false;
        for (const QString &c : out)
            if (c.compare(t, Qt::CaseSensitive) == 0)
            {
                dup = true;
                break;
            }
        if (!dup) out.append(t);
    }
    while (out.size() > maxItems) out.removeLast();
    return out;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), m_resultsModel(new SearchResultsModel(this)), m_proxyModel(new SearchResultsProxyModel(this)), m_delegate(new FileItemDelegate(this)), m_locateRunner(new LocateRunner(this))
{
    settings = new QSettings(this);
    ui->setupUi(this);
    m_toolTipBlocker = new ToolTipBlocker(this);
    m_toolTipBlocker->addExcludedWidget(ui->resultsTableView->viewport());
    qApp->installEventFilter(m_toolTipBlocker);
    const bool showToolTips = settings->value("showToolTips", true).toBool();
    ui->actionToolTips->setChecked(showToolTips);
    m_toolTipBlocker->setToolTipsEnabled(showToolTips);
    // Connected after setChecked(), so startup does not rewrite the setting
    connect(ui->actionToolTips, &QAction::toggled, this, &MainWindow::onToolTipsToggled);
    // Timer per aggiornare il testo relativo ("X min fa") ogni minuto
    m_dbAgeTimer = new QTimer(this);
    m_dbAgeTimer->setInterval(60000);
    connect(m_dbAgeTimer, &QTimer::timeout, this, &MainWindow::updateDbTimestamp);
    m_dbAgeTimer->start();
    m_kioActions = new KFileItemActions(this);
    m_kioActions->setParentWidget(this);
    setupWidgets();
    // Legge stato attuale e ultimo timestamp da systemd
    setupSystemdMonitor();
    onFilterColumnsChanged();
    setupTableView();
    setupWorker();
    setupConnections();
    m_flushTimer = new QTimer(this);
    m_flushTimer->setInterval(m_flushIntervalMillisecs);
    connect(m_flushTimer, &QTimer::timeout, this, &MainWindow::flushPendingResults);
    loadSettings();
    updateExportActions();
    installHistoryContextMenu(ui->comboSearch, QStringLiteral("history_searchPattern"));
    installHistoryContextMenu(ui->comboGrepFilter, QStringLiteral("history_grepPattern"));
    installHistoryContextMenu(ui->comboTableFilter, QStringLiteral("history_filterPattern"));
}

MainWindow::~MainWindow()
{
    m_metadataWorker->setActiveSearchId(0);
    m_locateRunner->cancelSearch();
    m_workerThread->quit();
    m_workerThread->wait();
    if (m_systemdSubscribed)
    {
        QDBusConnection systemBus = QDBusConnection::systemBus();
        if (systemBus.isConnected())
        {
            QDBusMessage msg = QDBusMessage::createMethodCall(
                    QStringLiteral("org.freedesktop.systemd1"),
                    QStringLiteral("/org/freedesktop/systemd1"),
                    QStringLiteral("org.freedesktop.systemd1.Manager"),
                    QStringLiteral("Unsubscribe"));
            msg.setAutoStartService(false);
            systemBus.send(msg);
        }
        m_systemdSubscribed = false;
    }
    delete ui;
}

void MainWindow::setupWorker()
{
    m_workerThread = new QThread(this);
    m_metadataWorker = new FileMetadataWorker(); // no parent: it will be moved
    m_metadataWorker->moveToThread(m_workerThread);
    connect(m_workerThread, &QThread::finished,
        m_metadataWorker, &QObject::deleteLater);
    connect(m_locateRunner, &LocateRunner::resultsReady,
        m_metadataWorker, &FileMetadataWorker::processBatch);
    connect(m_locateRunner, &LocateRunner::outputFinished,
        m_metadataWorker, &FileMetadataWorker::finishSearch);
    connect(m_metadataWorker, &FileMetadataWorker::batchReady,
        this, &MainWindow::onBatchReady);
    connect(m_metadataWorker, &FileMetadataWorker::searchFinished,
        this, &MainWindow::onWorkerSearchFinished);
    m_workerThread->start();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveSettings();
    QMainWindow::closeEvent(event);
}

void MainWindow::setupTableView()
{
    m_header = ui->resultsTableView->horizontalHeader();
    m_header->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_header, SIGNAL(customContextMenuRequested(QPoint)), this, SLOT(onHeaderContextMenu(QPoint)));
    m_proxyModel->setSourceModel(m_resultsModel);
    m_proxyModel->setDynamicSortFilter(true);
    ui->resultsTableView->setModel(m_proxyModel);
    ui->resultsTableView->setItemDelegate(m_delegate);
    ui->resultsTableView->setSortingEnabled(true);
    ui->resultsTableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->resultsTableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->resultsTableView->setWordWrap(false);
    ui->resultsTableView->verticalHeader()->setVisible(false);
    // m_view->setSortingEnabled(true);
    // m_view->horizontalHeader()->setSortIndicatorShown(true);
    ui->resultsTableView->setShowGrid(false);
    ui->resultsTableView->setAlternatingRowColors(true);
    ui->resultsTableView->setFocusPolicy(Qt::StrongFocus);
    ui->resultsTableView->horizontalHeader()->setStretchLastSection(true);
    ui->resultsTableView->verticalHeader()->setDefaultSectionSize(16);
    // ui->resultsTableView->verticalHeader()->setDefaultSectionSize(16);
    // ui->resultsTableView->verticalHeader()->setMaximumSectionSize(32);
    ui->resultsTableView->setDragEnabled(true); // Abilita il trascinamento
    ui->resultsTableView->setDragDropMode(QAbstractItemView::DragOnly); // Permette solo di trascinare verso l'esterno
    ui->resultsTableView->setDefaultDropAction(Qt::CopyAction);
    for (int i = 0; i < ColumnIndex::ColumnCount; ++i)
    {
        ui->resultsTableView->setColumnWidth(i, ColumnIndex::defaultWidth(i));
    }
    connect(ui->resultsTableView->selectionModel(),
        &QItemSelectionModel::selectionChanged,
        this, &MainWindow::updateExportActions);
}

void MainWindow::setupConnections()
{
    connect(m_modeGroup, SIGNAL(idClicked(int)),
        this, SLOT(onSearchModeChanged(int)));
    connect(m_modeGroup, &QButtonGroup::idClicked, this, [this](int id)
    { m_proxyModel->setResultType(static_cast<SearchResultsModel::ResultType>(id)); });
    connect(ui->btnSearch, &QPushButton::clicked, this, &MainWindow::onSearchRequested);
    // connect(ui->btnStop, &QPushButton::clicked, m_locateRunner, &LocateRunner::cancelSearch);
    connect(ui->btnStop, &QPushButton::clicked, this, &MainWindow::stopSearch);
    connect(ui->comboSearch->lineEdit(), &QLineEdit::returnPressed, this, &MainWindow::onSearchRequested);
    // connect(ui->comboSearch, &QComboBox::activated, this, &MainWindow::onSearchRequested);
    connect(ui->comboGrepFilter->lineEdit(), &QLineEdit::returnPressed, this, &MainWindow::onSearchRequested);
    // Segnali emessi da LocateRunner
    // connect(m_locateRunner, &LocateRunner::resultFound, this, &MainWindow::onResultFound);
    // connect(m_locateRunner, &LocateRunner::searchFinished, this, &MainWindow::onSearchFinished);
    connect(m_locateRunner, &LocateRunner::errorOccurred, this, &MainWindow::onErrorOccurred);
    // connect(m_locateRunner, &LocateRunner::stateChanged, this, &MainWindow::onSearchStateChanged);
    connect(ui->resultsTableView, &QTableView::customContextMenuRequested, this, &MainWindow::onTableViewContextMenuRequested);
    ui->statusbar->showMessage(tr("Ready"));
    connect(ui->checkBoxOnlyBasename, &QCheckBox::checkStateChanged, this, &MainWindow::checkBoxOnlyBasenameChanged);
    connect(ui->comboTableFilter->lineEdit(), &QLineEdit::textChanged,
        m_proxyModel, &SearchResultsProxyModel::setFilterPattern);
    // Usa &QCheckBox::toggled al posto di checkStateChanged
    connect(ui->chkFilterName, &QCheckBox::toggled, this, &MainWindow::onFilterColumnsChanged);
    connect(ui->chkFilterPath, &QCheckBox::toggled, this, &MainWindow::onFilterColumnsChanged);
    connect(m_proxyModel, &QAbstractItemModel::modelReset, this, &MainWindow::updateStatusBar);
    connect(m_proxyModel, &QAbstractItemModel::rowsInserted, this, &MainWindow::updateStatusBar);
    connect(m_proxyModel, &QAbstractItemModel::rowsRemoved, this, &MainWindow::updateStatusBar);
    // connect(ui->btnClearSearch, &QPushButton::clicked, this, &MainWindow::clearSearchText);
    // connect(ui->btnClearFilter, &QPushButton::clicked, this, &MainWindow::clearFilterText);
    // connect(ui->btnClearGrep, &QPushButton::clicked, this, &MainWindow::clearGrepText);
    connect(ui->comboSizeCondition, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &MainWindow::updateSizeFilter);
    connect(ui->spinSizeValue, QOverload<int>::of(&QSpinBox::valueChanged),
        this, &MainWindow::updateSizeFilter);
    connect(ui->comboSizeUnit, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &MainWindow::updateSizeFilter);
    connect(ui->btnSaveSearch, &QPushButton::clicked, this, [this]()
    { saveCurrentSearchToCombo(ui->comboSearch, QStringLiteral("history_searchPattern")); });
    connect(ui->btnSaveGrep, &QPushButton::clicked, this, [this]()
    { saveCurrentSearchToCombo(ui->comboGrepFilter, QStringLiteral("history_grepPattern")); });
    connect(ui->btnSaveFilter, &QPushButton::clicked, this, [this]()
    { saveCurrentSearchToCombo(ui->comboTableFilter, QStringLiteral("history_filterPattern")); });
    connect(ui->actionCopy_to_clipboard, SIGNAL(triggered()),
        this, SLOT(copyTableToClipboard()));
    connect(ui->actionExport_to_CSV, SIGNAL(triggered()),
        this, SLOT(exportTableToCsv()));
    connect(ui->actionCopy_path_list_to_clipboard, SIGNAL(triggered()),
        this, SLOT(copyPathsToClipboard()));
    connect(ui->actionCopy_URLs_to_clipboard, SIGNAL(triggered()),
        this, SLOT(copyFilesToClipboard()));
    // connect(m_proxyModel, SIGNAL(rowsInserted(QModelIndex, int, int)),
    // this, SLOT(updateExportActions()));
    // connect(m_proxyModel, SIGNAL(rowsRemoved(QModelIndex, int, int)),
    // this, SLOT(updateExportActions()));
    connect(m_proxyModel, SIGNAL(modelReset()),
        this, SLOT(updateExportActions()));
    connect(m_proxyModel, SIGNAL(layoutChanged()),
        this, SLOT(updateExportActions()));
    connect(m_kioActions, &KFileItemActions::error, this, [this](const QString & msg)
    {
        qWarning() << "Errore KFileItemActions:" << msg;
        QMessageBox::warning(this, tr("Errore apertura file"), msg);
    });
    connect(ui->actionInitialize, &QAction::triggered, this, &MainWindow::onActionInitializeTriggered);
}

void MainWindow::saveCurrentSearchToCombo(QComboBox *combo, const QString &historyKey)
{
    QString newText = combo->currentText().trimmed();
    if (newText.isEmpty() || newText.length() < 3) // MIN_SEARCH_CHARS)
    {
        return;
    }
    // Estraggo tutte le voci correnti in una QStringList
    QStringList history;
    for (int i = 0; i < combo->count(); ++i)
    {
        history.append(combo->itemText(i));
    }
    // Rimuovo eventuali duplicati (case-insensitive)
    history.removeIf([&newText](const QString & item)
    { return item.compare(newText, Qt::CaseSensitive) == 0; });
    // Inserisco il nuovo elemento in testa (MRU)
    history.prepend(newText);
    // Maintengo solo i primi MAX_ITEMS
    while (history.size() > m_maxHistorySize)
    {
        history.removeLast();
    }
    // Aggiorno la ComboBox bloccando i segnali per evitare loop
    const QSignalBlocker blocker(combo);
    combo->clear();
    combo->addItems(history);
    combo->setEditText(newText);
    // Salvo in QSettings
    settings->setValue(historyKey, history);
}

void MainWindow::clearSearchText()
{
    // ui->comboSearch->clear();
    ui->comboSearch->setCurrentText("");
    ui->comboSearch->setFocus();
}

void MainWindow::clearFilterText()
{
    // ui->comboTableFilter->clear();
    ui->comboTableFilter->setCurrentText("");
    ui->comboTableFilter->setFocus();
}

void MainWindow::clearGrepText()
{
    // ui->comboGrepFilter->clear();
    ui->comboGrepFilter->setCurrentText("");
    ui->comboGrepFilter->setFocus();
}

void MainWindow::onSearchRequested()
{
    const QString searchText = ui->comboSearch->currentText().trimmed();
    if (searchText.isEmpty())
        return;
    // New id first: queued batches of the old search become stale
    m_metadataWorker->setActiveSearchId(++m_currentSearchId);
    m_flushTimer->stop();
    m_pendingResults.clear();
    m_resultsModel->clear();
    // Salva l'eventuale ordinamento attivo e disattivalo sul proxy durante la ricerca
    if (m_proxyModel->sortColumn() >= 0)
    {
        m_savedSortColumn = m_proxyModel->sortColumn();
        m_savedSortOrder = m_proxyModel->sortOrder();
    }
    m_proxyModel->sort(-1); // Da ora le righe vengono solo accodate in fondo
    ui->resultsTableView->horizontalHeader()->setSectionsClickable(false);
    m_lastTotalResults = 0;
    m_lastElapsedTimeMs = 0;
    m_proxyModel->setDynamicSortFilter(false); // sort once, at the end
    m_searchTimer.start();
    m_flushTimer->start();
    setSearchingUi(true);
    setWindowTitle("QLocate - " + searchText);
    ui->statusbar->showMessage(tr("Searching..."));
    m_locateRunner->setPathFilter(ui->comboGrepFilter->currentText().trimmed(),
        ui->checkInvertPathFilter->isChecked());
    m_locateRunner->startSearch(m_currentSearchId, searchText,
        !ui->checkBoxCase->isChecked(),
        ui->checkBoxOnlyBasename->isChecked());
    updateExportActions();
}

void MainWindow::onBatchReady(quint64 searchId, const QVector<FileItem> &items)
{
    if (searchId != m_currentSearchId)
        return;
    m_pendingResults.append(items);
    if (m_pendingResults.size() >= m_batchSizeThreshold)
        flushPendingResults();
}
void MainWindow::onWorkerSearchFinished(quint64 searchId, int totalResults)
{
    if (searchId != m_currentSearchId)
        return;
    m_lastTotalResults = totalResults;
    m_lastElapsedTimeMs = m_searchTimer.elapsed();
    endSearch();
    updateStatusBar();
}

void MainWindow::setSearchingUi(bool searching)
{
    ui->btnSearch->setText(searching ? tr("Searching...") : tr("Search"));
    ui->btnSearch->setEnabled(!searching);
    ui->btnStop->setEnabled(searching);
}

void MainWindow::endSearch()
{
    m_flushTimer->stop(); // first: updateStatusBar() relies on it
    flushPendingResults();
    m_proxyModel->setDynamicSortFilter(true);
    setSearchingUi(false);
    ui->resultsTableView->horizontalHeader()->setSectionsClickable(true);
    if (m_savedSortColumn >= 0)
        m_proxyModel->sort(m_savedSortColumn, m_savedSortOrder); updateExportActions();
}

void MainWindow::abortSearch()
{
    m_metadataWorker->setActiveSearchId(++m_currentSearchId);
    endSearch();
    m_lastTotalResults = m_resultsModel->rowCount();
    m_lastElapsedTimeMs = m_searchTimer.isValid() ? m_searchTimer.elapsed() : 0;
}

void MainWindow::stopSearch()
{
    m_locateRunner->cancelSearch();
    abortSearch();
    ui->statusbar->showMessage(tr("Search stopped"));
}

void MainWindow::onErrorOccurred(const QString &errorMessage)
{
    abortSearch();
    ui->statusbar->showMessage(errorMessage);
}

/*
// cleanPath because cleaned by worker
void MainWindow::onResultFound(const QString &filePath)
{
    const QFileInfo fileInfo(filePath);
    if (!fileInfo.exists())
    {
        qDebug() << "File not found or inaccessible:" << filePath;
        return;
    }
    FileItem item;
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
    m_pendingResults.append(item);
}
*/

// void MainWindow::onSearchFinished(int totalResults, qint64 elapsedTimeMs)
// {
// m_lastTotalResults = totalResults;
// m_lastElapsedTimeMs = elapsedTimeMs;
// updateStatusBar();
// }

/*
void MainWindow::onSearchFinished(int totalResults, qint64 elapsedTimeMs)
{
    // 1. Ferma il timer del buffer
    m_flushTimer->stop();
    // 2. Scarica gli ultimi elementi rimasti nel buffer temporaneo
    flushPendingResults();
    // 3. Riavvia l'ordinamento dinamico del Proxy Model a ricerca ultimata
    // m_proxyModel->setDynamicSortFilter(true);
    // 4. Salva o aggiorna le variabili di stato (se le usi per la statusbar)
    m_lastTotalResults = totalResults;
    m_lastElapsedTimeMs = elapsedTimeMs;
    // 5. Aggiorna la statusbar
    updateStatusBar();
}
*/

void MainWindow::updateStatusBar()
{
    const int visibleResults = m_proxyModel->rowCount();
    if (m_flushTimer->isActive())
    {
        const qint64 elapsedMs = m_searchTimer.elapsed();
        const QString elapsedTime =
            (elapsedMs < 5000)
            ? QString("%1 ms").arg(elapsedMs)
            : QString("%1 seconds").arg(elapsedMs / 1000);
        ui->statusbar->showMessage(
            QString("Searching... Elapsed time: %1 - %2 items found so far...")
            .arg(elapsedTime)
            .arg(visibleResults));
        return;
    }
    const QString elapsedTime =
        (m_lastElapsedTimeMs < 5000)
        ? QString("%1 ms").arg(m_lastElapsedTimeMs)
        : QString("%1 seconds").arg(m_lastElapsedTimeMs / 1000);
    if (visibleResults != m_lastTotalResults)
    {
        ui->statusbar->showMessage(
            QString("Search completed in %1: %2 of %3 items displayed")
            .arg(elapsedTime)
            .arg(visibleResults)
            .arg(m_lastTotalResults));
    }
    else
    {
        ui->statusbar->showMessage(
            QString("Search completed in %1: %2 items found")
            .arg(elapsedTime)
            .arg(m_lastTotalResults));
    }
    updateExportActions();
}

/*
void MainWindow::onSearchStateChanged(bool isRunning)
{
    if (isRunning)
    {
        ui->btnSearch->setText(tr("Searching..."));
        ui->btnSearch->setEnabled(false);
        ui->btnStop->setEnabled(true);
        ui->statusbar->showMessage(tr("Searching..."));
    }
    else
    {
        ui->btnSearch->setText(tr("Search"));
        ui->btnSearch->setEnabled(true);
        ui->btnStop->setEnabled(false);
        flushPendingResults();
        m_flushTimer->stop();
    }
}
*/

void MainWindow::loadSettings()
{
    // QSettings settings;
    if (settings->contains("Geometry"))
    {
        restoreGeometry(settings->value("Geometry").toByteArray());
    }
    if (settings->contains("WindowState"))
    {
        restoreState(settings->value("WindowState").toByteArray());
    }
    if (m_header != nullptr && settings->contains("ColumnState"))
    {
        m_header->restoreState(settings->value("ColumnState").toByteArray());
    }
    bool bOnlyBasename = settings->value("OnlyBasename", false).toBool();
    ui->checkBoxOnlyBasename->setChecked(bOnlyBasename);
    bool bCaseSensitive = settings->value("caseSensitive", false).toBool();
    ui->checkBoxCase->setChecked(bCaseSensitive);
    int conditionIdx = settings->value(QStringLiteral("fileSize_conditionIndex"), 0).toInt();
    int sizeVal = settings->value(QStringLiteral("fileSize_sizeValue"), 0).toInt();
    int unitIdx = settings->value(QStringLiteral("fileSize_unitIndex"), 0).toInt();
    // qDebug()<< "fileSize_conditionIndex"<<conditionIdx;
    if (conditionIdx >= 0 && conditionIdx < ui->comboSizeCondition->count())
    {
        ui->comboSizeCondition->setCurrentIndex(conditionIdx);
    }
    ui->spinSizeValue->setValue(sizeVal);
    if (unitIdx >= 0 && unitIdx < ui->comboSizeUnit->count())
    {
        ui->comboSizeUnit->setCurrentIndex(unitIdx);
    }
    ui->checkInvertPathFilter->setChecked(settings->value("grep_invertFilter", false).toBool());
    // Block signals for all restored UI controls during bulk population
    // const QSignalBlocker bOnlyFiles(ui->checkBoxOnlyFile);
    // const QSignalBlocker bCond(ui->comboSizeCondition);
    // const QSignalBlocker bSize(ui->spinSizeValue);
    // const QSignalBlocker bUnit(ui->comboSizeUnit);
    // const QSignalBlocker bInvert(ui->checkInvertPathFilter);
    // const QSignalBlocker bName(ui->chkFilterName);
    // const QSignalBlocker bPath(ui->chkFilterPath);
    ui->chkFilterName->setChecked(settings->value("filter_filename", true).toBool());
    ui->chkFilterPath->setChecked(settings->value("filter_path", false).toBool());
    // onFilterColumnsChanged();
    // Ripristino storico ricerca principale
    QStringList searchHistory = settings->value(QStringLiteral("history_searchPattern")).toStringList();
    if (!searchHistory.isEmpty())
    {
        const QSignalBlocker blocker(ui->comboSearch);
        ui->comboSearch->clear();
        ui->comboSearch->addItems(searchHistory);
        ui->comboSearch->setEditText(QString()); // O imposta il testo dell'ultima ricerca
    }
    // Ripristino storico filtro grep
    QStringList grepHistory = settings->value(QStringLiteral("history_grepPattern")).toStringList();
    if (!grepHistory.isEmpty())
    {
        const QSignalBlocker blocker(ui->comboGrepFilter);
        ui->comboGrepFilter->clear();
        ui->comboGrepFilter->addItems(grepHistory);
        ui->comboGrepFilter->setEditText(QString());
    }
    // Ripristino storico filtro tableview
    QStringList filterHistory = settings->value(QStringLiteral("history_filterPattern")).toStringList();
    if (!filterHistory.isEmpty())
    {
        const QSignalBlocker blocker(ui->comboTableFilter);
        ui->comboTableFilter->clear();
        ui->comboTableFilter->addItems(filterHistory);
        ui->comboTableFilter->setEditText(QString());
    }
    ui->comboSearch->setCurrentText(settings->value(QStringLiteral("comboSearch"), "").toString());
    ui->comboSearch->lineEdit()->selectAll();
    ui->comboGrepFilter->setCurrentText(settings->value(QStringLiteral("comboGrepFilter"), "").toString());
    ui->comboTableFilter->setCurrentText(settings->value(QStringLiteral("comboTableFilter"), "").toString());
    int savedId = settings->value("SearchMode", ModeAll).toInt();
    QAbstractButton *btn = m_modeGroup->button(savedId);
    if (!btn)
    {
        btn = m_modeGroup->button(ModeAll);
        savedId = ModeAll; // <-- importante: allinea l'id al fallback
    }
    btn->setChecked(true);
    // Applica subito al proxy, senza aspettare un click
    m_proxyModel->setResultType(static_cast<SearchResultsModel::ResultType>(savedId));
    m_maxHistorySize = settings->value("maxHistorySize", 50).toInt();
    m_flushIntervalMillisecs = settings->value("flushIntervalMillisecs", 1000).toInt();
    m_flushTimer->setInterval(m_flushIntervalMillisecs);
    m_batchSizeThreshold = settings->value("batchSizeThreshold", 2000).toInt();
}

void MainWindow::saveSettings()
{
    // QSettings settings;
    settings->setValue("Geometry", saveGeometry());
    settings->setValue("WindowState", saveState());
    if (m_header != nullptr)
    {
        settings->setValue("ColumnState", m_header->saveState());
    }
    settings->setValue(QStringLiteral("grep_invertFilter"), ui->checkInvertPathFilter->isChecked());
    settings->setValue(QStringLiteral("filter_filename"), ui->chkFilterName->isChecked());
    settings->setValue(QStringLiteral("filter_path"), ui->chkFilterPath->isChecked());
    settings->setValue(QStringLiteral("comboSearch"), ui->comboSearch->currentText());
    settings->setValue(QStringLiteral("comboGrepFilter"), ui->comboGrepFilter->currentText());
    settings->setValue(QStringLiteral("comboTableFilter"), ui->comboTableFilter->currentText());
    settings->setValue(QStringLiteral("caseSensitive"), ui->checkBoxCase->isChecked());
    int modeId = m_modeGroup->checkedId();
    if (modeId == -1) modeId = ModeAll;
    settings->setValue("SearchMode", modeId);
}

void MainWindow::onTableViewContextMenuRequested(const QPoint &pos)
{
    QModelIndex index = ui->resultsTableView->indexAt(pos);
    const bool isRowSelected = index.isValid();
    QMenu contextMenu(this);
    // Create action instances
    QAction *copyFilenameAction = new QAction(QStringLiteral("Copy Filename"), &contextMenu);
    QAction *copyPathAction = new QAction(QStringLiteral("Copy Path"), &contextMenu);
    QAction *copyFullPathAction = new QAction(QStringLiteral("Copy Full Path"), &contextMenu);
    QAction *showInFileManagerAction = new QAction(QStringLiteral("Open in File Manager"), &contextMenu);
    showInFileManagerAction->setIcon(QIcon::fromTheme("system-file-manager"));
    QAction *openConsoleAction = new QAction(QStringLiteral("Open terminal in path"), &contextMenu);
    openConsoleAction->setIcon(QIcon::fromTheme("utilities-terminal"));
    QAction *propertiesAction = new QAction(QStringLiteral("Properties"), &contextMenu);
    propertiesAction->setIcon(QIcon::fromTheme("dialog-object-properties"));
    QAction *deleteAction = new QAction(QStringLiteral("Delete"), &contextMenu);
    deleteAction->setIcon(QIcon::fromTheme("delete"));
    QAction *moveToTrashAction = new QAction(QStringLiteral("Trash"), &contextMenu);
    moveToTrashAction->setIcon(QIcon::fromTheme("trash-empty"));
    // Enable actions only if a valid row was clicked
    copyFilenameAction->setEnabled(isRowSelected);
    copyPathAction->setEnabled(isRowSelected);
    copyFullPathAction->setEnabled(isRowSelected);
    showInFileManagerAction->setEnabled(isRowSelected);
    openConsoleAction->setEnabled(isRowSelected);
    deleteAction->setEnabled(isRowSelected);
    moveToTrashAction->setEnabled(isRowSelected);
    propertiesAction->setEnabled(isRowSelected);
    // Connect signals to slots
    connect(copyFilenameAction, &QAction::triggered, this, &MainWindow::onActionCopyFilenameTriggered);
    connect(copyPathAction, &QAction::triggered, this, &MainWindow::onActionCopyPathTriggered);
    connect(copyFullPathAction, &QAction::triggered, this, &MainWindow::onActionCopyFullPathTriggered);
    connect(showInFileManagerAction, &QAction::triggered, this, &MainWindow::onActionShowInFileManagerTriggered);
    connect(deleteAction, &QAction::triggered, this, [this]()
    { deleteSelectedRows(false); });
    connect(moveToTrashAction, &QAction::triggered, this, [this]()
    { deleteSelectedRows(true); });
    // Populate menu layout
    contextMenu.addAction(copyFilenameAction);
    contextMenu.addAction(copyPathAction);
    contextMenu.addAction(copyFullPathAction);
    contextMenu.addSeparator();
    // --- INTEGRAZIONE KIO: Sottomenu "Apri con..." ---
    if (isRowSelected)
    {
        // Mappatura dall'eventuale ProxyModel al SourceModel
        QModelIndex sourceIndex = index;
        if (auto *proxyModel = qobject_cast<const QAbstractProxyModel *>(index.model()))
        {
            sourceIndex = proxyModel->mapToSource(index);
        }
        const int row = sourceIndex.row();
        const QString filename = m_resultsModel->index(row, ColumnIndex::Name).data(Qt::DisplayRole).toString();
        const QString path = m_resultsModel->index(row, ColumnIndex::Path).data(Qt::DisplayRole).toString();
        QString rawFullPath = QDir(path).filePath(filename);
        QString fullPath = QFileInfo(rawFullPath).absoluteFilePath();
        if (!fullPath.isEmpty() && QFileInfo::exists(fullPath))
        {
            QUrl fileUrl = QUrl::fromLocalFile(fullPath);
            QMimeDatabase mimeDb;
            QMimeType mime = mimeDb.mimeTypeForFile(fullPath);
            KFileItem item(fileUrl, mime.name());
            KFileItemList itemList;
            itemList << item;
            m_kioActions->setItemListProperties(KFileItemListProperties(itemList));
            m_kioActions->insertOpenWithActionsTo(nullptr, &contextMenu, QStringList());
            connect(propertiesAction, &QAction::triggered, this, [this, item]()
            { KPropertiesDialog::showDialog(item, this); });
            const QString targetDir = QFileInfo(path).absoluteFilePath();
            if (!targetDir.isEmpty() && QDir(targetDir).exists())
            {
                openConsoleAction->setEnabled(true);
                connect(openConsoleAction, &QAction::triggered, this, [this, targetDir]()
                {
                    auto *job = new KTerminalLauncherJob(QString(), this);
                    job->setWorkingDirectory(targetDir);
                    connect(job, &KJob::result, this, [this, targetDir](KJob * finishedJob)
                    {
                        if (finishedJob->error() == 0)
                        {
                            return;
                        }
                        // Fallback per LXQt / altri DE se konsole o kdeglobals non sono configurati
                        static const QStringList terminals =
                        {
                            QStringLiteral("xdg-terminal-exec"),
                            QStringLiteral("qterminal"),
                            QStringLiteral("konsole"),
                            QStringLiteral("xfce4-terminal"),
                            QStringLiteral("gnome-terminal"),
                            QStringLiteral("lxterminal"),
                            QStringLiteral("mate-terminal"),
                            QStringLiteral("alacritty"),
                            QStringLiteral("kitty"),
                            QStringLiteral("xterm")
                        };
                        for (const QString &term : terminals)
                        {
                            const QString exe = QStandardPaths::findExecutable(term);
                            if (!exe.isEmpty() && QProcess::startDetached(exe, {}, targetDir))
                            {
                                return;
                            }
                        }
                        QMessageBox::warning(this, tr("Error"),
                            tr("Unable to open terminal:\n%1").arg(finishedJob->errorString()));
                    });
                    job->start();
                });
            }
        }
    }
    contextMenu.addAction(showInFileManagerAction);
    contextMenu.addAction(openConsoleAction);
    contextMenu.addAction(propertiesAction);
    contextMenu.addSeparator();
    contextMenu.addAction(moveToTrashAction);
    contextMenu.addAction(deleteAction);
    // Show menu at global cursor position
    contextMenu.exec(ui->resultsTableView->viewport()->mapToGlobal(pos));
}

void MainWindow::onActionCopyFilenameTriggered()
{
    QModelIndex currentIndex = ui->resultsTableView->currentIndex();
    if (!currentIndex.isValid())
    {
        return;
    }
    // Retrieve column 0 (Filename) for the selected row via the proxy model
    QModelIndex filenameIndex = ui->resultsTableView->model()->index(currentIndex.row(), ColumnIndex::Name);
    QString filename = filenameIndex.data().toString();
    QApplication::clipboard()->setText(filename);
}

void MainWindow::onActionCopyPathTriggered()
{
    QModelIndex currentIndex = ui->resultsTableView->currentIndex();
    if (!currentIndex.isValid())
    {
        return;
    }
    // Retrieve column 1 (Path) for the selected row via the proxy model
    QModelIndex pathIndex = ui->resultsTableView->model()->index(currentIndex.row(), ColumnIndex::Path);
    QString path = pathIndex.data().toString();
    QApplication::clipboard()->setText(path);
}

void MainWindow::onActionCopyFullPathTriggered()
{
    // Retrieve selected model index from view
    QModelIndex proxyIndex = ui->resultsTableView->currentIndex();
    if (!proxyIndex.isValid())
    {
        return;
    }
    // Map current proxy index to underlying source model index
    QModelIndex sourceIndex = m_proxyModel->mapToSource(proxyIndex);
    if (!sourceIndex.isValid())
    {
        return;
    }
    const int row = sourceIndex.row();
    // Fetch filename (Column 0) and path (Column 1) directly from source model
    const QString filename = m_resultsModel->index(row, ColumnIndex::Name).data(Qt::DisplayRole).toString();
    const QString path = m_resultsModel->index(row, ColumnIndex::Path).data(Qt::DisplayRole).toString();
    // Construct full path using QDir to ensure clean slash/backslash normalization
    const QString fullPath = QDir(path).filePath(filename);
    QApplication::clipboard()->setText(fullPath);
}

void MainWindow::deleteSelectedRows(bool moveToTrash)
{
    const bool confirmDelete = settings->value(QStringLiteral("ConfirmDelete"), true).toBool();
    const bool confirmTrash = settings->value(QStringLiteral("ConfirmTrash"), true).toBool();
    const bool needsConfirm = moveToTrash ? confirmTrash : confirmDelete;
    auto *selModel = ui->resultsTableView->selectionModel();
    if (!selModel)
    {
        return;
    }
    // 1. Raccoglie tutte le righe sorgente uniche selezionate
    // (funziona sia con SelectRows che con SelectItems)
    QSet<int> uniqueRows;
    const QModelIndexList selected = selModel->selectedIndexes();
    for (const QModelIndex &proxyIdx : selected)
    {
        if (!proxyIdx.isValid())
        {
            continue;
        }
        const QModelIndex sourceIdx = m_proxyModel->mapToSource(proxyIdx);
        if (sourceIdx.isValid())
        {
            uniqueRows.insert(sourceIdx.row());
        }
    }
    if (uniqueRows.isEmpty())
    {
        return;
    }
    // 2. Ordina gli indici in ordine DECRESCENTE (dal basso verso l'alto)
    // Così removeRow(row) non sposta gli indici delle righe ancora da processare
    QList<int> rows(uniqueRows.cbegin(), uniqueRows.cend());
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    // 3. Messaggio di conferma adeguato (singolo o multiplo)
    QString confirmMsg;
    if (rows.size() == 1)
    {
        const int r = rows.first();
        const QString fullPath = QDir(m_resultsModel->index(r, ColumnIndex::Path).data(Qt::DisplayRole).toString())
            .filePath(m_resultsModel->index(r, ColumnIndex::Name).data(Qt::DisplayRole).toString());
        confirmMsg = moveToTrash
            ? tr("Are you sure you want to move this item to the Trash?\n\n%1").arg(fullPath)
            : tr("Are you sure you want to permanently delete this item?\n\n%1").arg(fullPath);
    }
    else
    {
        confirmMsg = moveToTrash
            ? tr("Are you sure you want to move %1 selected items to the Trash?").arg(rows.size())
            : tr("Are you sure you want to permanently delete %1 selected items?").arg(rows.size());
    }
    if (needsConfirm)
    {
        const auto reply = QMessageBox::warning(
                this,
                moveToTrash ? tr("Confirm Move to Trash") : tr("Confirm Permanent Deletion"),
                confirmMsg,
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No);
        if (reply != QMessageBox::Yes)
        {
            return;
        }
    }
    // 4. Esegue l'operazione su ogni riga selezionata
    QStringList failedItems;
    for (int row : rows)
    {
        const QString filename = m_resultsModel->index(row, ColumnIndex::Name).data(Qt::DisplayRole).toString();
        const QString path = m_resultsModel->index(row, ColumnIndex::Path).data(Qt::DisplayRole).toString();
        const QString fullPath = QDir(path).filePath(filename);
        bool ok = false;
        if (moveToTrash)
        {
            ok = QFile::moveToTrash(fullPath);
        }
        else
        {
            QFileInfo info(fullPath);
            if (info.isDir() && !info.isSymLink())
            {
                ok = QDir(fullPath).removeRecursively();
            }
            else
            {
                ok = QFile::remove(fullPath);
            }
        }
        if (ok)
        {
            m_resultsModel->removeRow(row);
        }
        else
        {
            failedItems << fullPath;
        }
    }
    // 5. Eventuale riepilogo degli errori
    if (!failedItems.isEmpty())
    {
        QMessageBox::critical(
            this,
            tr("Operation Error"),
            tr("Failed to process %1 item(s):\n\n%2")
            .arg(failedItems.size())
            .arg(failedItems.join(QLatin1Char('\n'))));
    }
}

/*
void MainWindow::onActionDeleteRowTriggered()
{
    // 1. Recupera l'indice visivo selezionato nella QTableView
    QModelIndex proxyIndex = ui->resultsTableView->currentIndex();
    if (!proxyIndex.isValid())
    {
        return;
    }
    // 2. Mappa l'indice visivo (Proxy) all'indice reale del modello dati (Source)
    QModelIndex sourceIndex = m_proxyModel->mapToSource(proxyIndex);
    if (!sourceIndex.isValid())
    {
        return;
    }
    const int row = sourceIndex.row();
    // 3. Estrae il nome del file (Colonna 0) e il percorso (Colonna 1)
    const QString filename = m_resultsModel->index(row, ColumnIndex::Name).data(Qt::DisplayRole).toString();
    const QString path = m_resultsModel->index(row, ColumnIndex::Path).data(Qt::DisplayRole).toString();
    const QString fullPath = QDir(path).filePath(filename);
    // 4. Verifica se l'elemento selezionato è un file o una cartella
    QFileInfo fileInfo(fullPath);
    const bool isDirectory = fileInfo.isDir();
    // 5. Prepara il messaggio di conferma in base al tipo di elemento
    QString warningMsg = isDirectory
        ? QStringLiteral("Are you sure you want to permanently delete this folder and all its contents?\n\n%1").arg(fullPath)
        : QStringLiteral("Are you sure you want to permanently delete this file?\n\n%1").arg(fullPath);
    // 6. Mostra la finestra di dialogo QMessageBox per chiedere conferma
    QMessageBox::StandardButton reply;
    reply = QMessageBox::warning(
            this,
            QStringLiteral("Confirm Deletion"),
            warningMsg,
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::No // Pulsante predefinito selezionato per sicurezza
        );
    if (reply != QMessageBox::Yes)
    {
        return; // L'utente ha annullato l'operazione
    }
    // 7. Esegue l'eliminazione fisica dal file system
    bool deleted = false;
    if (isDirectory)
    {
        QDir dir(fullPath);
        deleted = dir.removeRecursively(); // Cancella la cartella e tutto il suo contenuto
    }
    else
    {
        deleted = QFile::remove(fullPath); // Cancella il singolo file
    }
    // 8. Se l'eliminazione ha avuto successo, rimuove la riga dalla tabella
    if (deleted)
    {
        m_resultsModel->removeRow(row);
    }
    else
    {
        // Se si verificano errori (es. permessi insufficienti), mostra un messaggio di errore
        QMessageBox::critical(
            this,
            QStringLiteral("Deletion Error"),
            QStringLiteral("Failed to delete the selected item. Check your system permissions."));
    }
}
*/

void MainWindow::onActionShowInFileManagerTriggered()
{
    QModelIndex proxyIndex = ui->resultsTableView->currentIndex();
    if (!proxyIndex.isValid())
    {
        return;
    }
    QModelIndex sourceIndex = m_proxyModel->mapToSource(proxyIndex);
    if (!sourceIndex.isValid())
    {
        return;
    }
    const int row = sourceIndex.row();
    // Retrieve file data from the model
    const QString filename = m_resultsModel->index(row, ColumnIndex::Name).data(Qt::DisplayRole).toString();
    const QString path = m_resultsModel->index(row, ColumnIndex::Path).data(Qt::DisplayRole).toString();
    const QString fullPath = QDir(path).filePath(filename);
    QFileInfo fileInfo(fullPath);
    if (!fileInfo.exists() && !fileInfo.isSymLink())
    {
        return;
    }
    const bool followSymlinks = settings->value("followSymlinks", false).toBool();
    QString targetPath = followSymlinks ? fileInfo.canonicalFilePath() : fileInfo.absoluteFilePath();
    if (targetPath.isEmpty())
    {
        targetPath = fileInfo.absoluteFilePath();
    }
    // QString canonicalPath;
    // if (followSymlinks) canonicalPath = fileInfo.canonicalFilePath();
    // else canonicalPath = fileInfo.absoluteFilePath();
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
    const bool isKde = desktop.contains("kde") || desktop.contains("plasma");
    // QSettings settings;
    const bool forceDolphin = settings->value("ForceDolphin", !isKde).toBool();
    if (!forceDolphin)
    {
        // 1. Primary method: Call org.freedesktop.FileManager1 via D-Bus (native Plasma/Dolphin)
        QDBusMessage message = QDBusMessage::createMethodCall(
                QStringLiteral("org.freedesktop.FileManager1"),
                QStringLiteral("/org/freedesktop/FileManager1"),
                QStringLiteral("org.freedesktop.FileManager1"),
                QStringLiteral("ShowItems"));
        const QStringList uriList = {QUrl::fromLocalFile(targetPath).toString()};
        message << uriList << QStringLiteral(""); // Empty startup ID
        QDBusMessage response = QDBusConnection::sessionBus().call(message);
        // If D-Bus call succeeded, we are done
        if (response.type() == QDBusMessage::ReplyMessage)
        {
            return;
        }
    }
    // 2. Secondary fallback: Launch Dolphin directly with --select flag
    QStringList args;
    args << QStringLiteral("--select") << targetPath;
    if (!QProcess::startDetached(QStringLiteral("dolphin"), args))
    {
        // 3. Final fallback: Open parent directory via default application
        QDesktopServices::openUrl(QUrl::fromLocalFile(fileInfo.absolutePath()));
    }
}

void MainWindow::on_actionExit_triggered()
{
    close();
    // qApp->exit();
}


void MainWindow::on_actionAbout_Qt_triggered()
{
    qApp->aboutQt();
}

void MainWindow::on_actionUpdate_database_triggered()
{
    // Disable the action while running to avoid double clicks
    ui->actionUpdate_database->setEnabled(false);
    // ui->statusbar->showMessage(tr("Updating database..."));
    m_updateProcess = new QProcess(this);
    connect(m_updateProcess, &QProcess::finished,
        this, &MainWindow::onUpdateDatabaseFinished);
    connect(m_updateProcess, &QProcess::errorOccurred,
        this, &MainWindow::onUpdateDatabaseError);
    const QStringList arguments =
    {
        QStringLiteral("systemctl"),
        QStringLiteral("start"),
        QStringLiteral("plocate-updatedb.service")
    };
    m_updateProcess->start(QStringLiteral("pkexec"), arguments);
}

void MainWindow::onUpdateDatabaseFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    if (exitStatus == QProcess::NormalExit && exitCode == 0)
    {
        ui->statusbar->showMessage(tr("Database updated successfully."));
    }
    else if (exitStatus == QProcess::NormalExit && exitCode == 126)
    {
        // pkexec: the user dismissed the authentication dialog
        ui->statusbar->showMessage(tr("Database update canceled."));
    }
    else
    {
        // Includes 127: not authorized, or authorization could not be obtained
        qWarning() << "Failed to update database. Exit code:" << exitCode
            << "Exit status:" << exitStatus;
        ui->statusbar->showMessage(tr("Failed to update database."));
    }
    cleanupUpdateProcess();
}

void MainWindow::onUpdateDatabaseError(QProcess::ProcessError error)
{
    qCritical() << "QProcess error occurred:" << error;
    // Other errors (e.g. Crashed) are followed by finished(), handled there
    if (error != QProcess::FailedToStart)
        return;
    const QString details = m_updateProcess->errorString();
    cleanupUpdateProcess();
    ui->statusbar->showMessage(tr("Error starting update process."), 30000);
    QMessageBox::critical(this, tr("Update database"),
        tr("Unable to start 'pkexec'. Please ensure 'polkit' "
            "is installed and configured.\n\nDetails: %1")
        .arg(details));
}

void MainWindow::cleanupUpdateProcess()
{
    m_updateProcess->deleteLater();
    m_updateProcess = nullptr;
    ui->actionUpdate_database->setEnabled(true);
}

/*
void MainWindow::on_actionUpdate_database_triggered()
{
    auto *process = new QProcess(this);
    const QString program = QStringLiteral("pkexec");
    const QStringList arguments =
    {
        QStringLiteral("systemctl"),
        QStringLiteral("start"),
        QStringLiteral("plocate-updatedb.service")
    };
    // Disabilita l'azione durante l'esecuzione per evitare doppi clic
    ui->actionUpdate_database->setEnabled(false);
    QPointer<QProcess> safeProcess(process);
    QObject::connect(process, &QProcess::finished, this, [this, safeProcess](int exitCode, QProcess::ExitStatus exitStatus)
    {
        ui->actionUpdate_database->setEnabled(true);
        if (!safeProcess) return;
        if (exitStatus == QProcess::NormalExit && exitCode == 0)
        {
            qInfo() << "File database updated successfully.";
            ui->statusbar->showMessage(tr("Database updated successfully."));
        }
        else if (exitCode == 126 || exitCode == 127)
        {
            // Codice standard di pkexec quando l'utente chiude o annulla il prompt della password
            qInfo() << "Database update canceled by user.";
            ui->statusbar->showMessage(tr("Database update canceled."), 5000);
        }
        else
        {
            qWarning() << "Failed to update database. Exit code:" << exitCode
                << "Exit status:" << exitStatus;
            ui->statusbar->showMessage(tr("Failed to update database."), 5000);
        }
        safeProcess->deleteLater();
    });
    QObject::connect(process, &QProcess::errorOccurred, this, [this, safeProcess](QProcess::ProcessError error)
    {
        ui->actionUpdate_database->setEnabled(true);
        if (!safeProcess) return;
        qCritical() << "QProcess error occurred:" << error;
        ui->statusbar->showMessage(tr("Error starting update process."), 5000);
        safeProcess->deleteLater();
    });
    process->start(program, arguments);
    //ui->statusbar->showMessage(tr("Updating database..."));
}
*/

void MainWindow::checkBoxOnlyBasenameChanged()
{
    bool bOnlyBasename = ui->checkBoxOnlyBasename->isChecked();
    settings->setValue("OnlyBasename", bOnlyBasename);
}

void MainWindow::onFilterColumnsChanged()
{
    // Se l'utente le despunta entrambe, riattiviamo Nome per evitare lo stato vuoto
    // if (!ui->chkFilterName->isChecked() && !ui->chkFilterPath->isChecked()) {
    // ui->chkFilterName->setChecked(true);
    // return;
    // }
    QSet<int> activeColumns;
    if (ui->chkFilterName->isChecked()) activeColumns.insert(ColumnIndex::Name);
    if (ui->chkFilterPath->isChecked()) activeColumns.insert(ColumnIndex::Path);
    settings->setValue(QStringLiteral("filter_filename"), ui->chkFilterName->isChecked());
    settings->setValue(QStringLiteral("filter_path"), ui->chkFilterPath->isChecked());
    m_proxyModel->setFilterColumns(activeColumns);
}

void MainWindow::updateSizeFilter()
{
    int condIndex = ui->comboSizeCondition->currentIndex();
    // 0 = Nessun filtro attivo
    if (condIndex == 0)
    {
        m_proxyModel->setSizeFilter(SearchResultsProxyModel::SizeCondition::None, 0);
        ui->spinSizeValue->setEnabled(false);
        ui->comboSizeUnit->setEnabled(false);
        settings->setValue(QStringLiteral("fileSize_conditionIndex"), ui->comboSizeCondition->currentIndex());
        return;
    }
    ui->spinSizeValue->setEnabled(true);
    ui->comboSizeUnit->setEnabled(true);
    SearchResultsProxyModel::SizeCondition condition = (condIndex == 1)
        ? SearchResultsProxyModel::SizeCondition::GreaterOrEqual
        : SearchResultsProxyModel::SizeCondition::LessOrEqual;
    // Conversione precisa in byte
    double value = ui->spinSizeValue->value();
    qint64 multiplier = 1024; // Default KB
    QString unit = ui->comboSizeUnit->currentText().toUpper();
    if (unit.contains(QStringLiteral("MB")))
    {
        multiplier = 1024 * 1024;
    }
    else if (unit.contains(QStringLiteral("GB")))
    {
        multiplier = 1024ULL * 1024ULL * 1024ULL;
    }
    qint64 targetBytes = static_cast<qint64>(value * multiplier);
    m_proxyModel->setSizeFilter(condition, targetBytes);
    settings->setValue(QStringLiteral("fileSize_conditionIndex"), ui->comboSizeCondition->currentIndex());
    // qDebug() << "fileSize_conditionIndex"<<ui->comboSizeCondition->currentIndex();
    settings->setValue(QStringLiteral("fileSize_sizeValue"), ui->spinSizeValue->value());
    settings->setValue(QStringLiteral("fileSize_unitIndex"), ui->comboSizeUnit->currentIndex());
}

void MainWindow::onSearchModeChanged(int modeId)
{
    // Handle ModeAll, ModeFilesOnly, ModeDirsOnly
    Q_UNUSED(modeId);
}

void MainWindow::setupWidgets()
{
    // ui->comboSearch->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    // ui->comboGrepFilter->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    // ui->comboTableFilter->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_modeGroup = new QButtonGroup(this);
    m_modeGroup->addButton(ui->radioAll, ModeAll);
    m_modeGroup->addButton(ui->radioFilesOnly, ModeFilesOnly);
    m_modeGroup->addButton(ui->radioDirsOnly, ModeDirsOnly);
    ui->btnStop->setEnabled(false);
    ui->chkFilterName->setChecked(settings->value("filter_filename", true).toBool());
    ui->chkFilterPath->setChecked(settings->value("filter_path", false).toBool());
    // ui->chkFilterName->setChecked(true);
    /*
    QIcon clearIcon = QIcon::fromTheme(QStringLiteral("edit-clear"));
    // 2. Se l'icona è valida, la estraiamo e la specchiamo orizzontalmente
    if (!clearIcon.isNull())
    {
        // Dimensione tipica per l'icona di un pulsante di testo (16x16 o 22x22)
        QPixmap pixmap = clearIcon.pixmap(16, 16);
        // Specchia orizzontalmente usando QTransform
        QTransform transform;
        transform.scale(-1, 1); // -1 sull'asse X per specchiare orizzontalmente
        QPixmap flippedPixmap = pixmap.transformed(transform, Qt::SmoothTransformation);
        // Reimposta l'icona ribaltata sui pulsanti
        ui->btnClearSearch->setIcon(QIcon(flippedPixmap));
        ui->btnClearGrep->setIcon(QIcon(flippedPixmap));
        ui->btnClearFilter->setIcon(QIcon(flippedPixmap));
    }
    */
    ui->comboSearch->setFocus();
    // ui->btnClearSearch->setVisible(false);
    // ui->btnClearGrep->setVisible(false);
    // ui->btnClearFilter->setVisible(false);
    ui->comboSearch->lineEdit()->setClearButtonEnabled(true);
    ui->comboGrepFilter->lineEdit()->setClearButtonEnabled(true);
    ui->comboTableFilter->lineEdit()->setClearButtonEnabled(true);
    ui->comboSearch->setObjectName("\"Search term\"");
    ui->comboGrepFilter->setObjectName("\"Search filter\"");
    ui->comboTableFilter->setObjectName("\"Filter results\"");
    ui->btnSearch->setFocusPolicy(Qt::NoFocus);
    ui->btnStop->setFocusPolicy(Qt::NoFocus);
    // Barra di avanzamento indeterminata (nascosta finché non parte updatedb)
    m_dbProgressBar = new QProgressBar(this);
    m_dbProgressBar->setRange(0, 0);
    m_dbProgressBar->setMaximumWidth(100);
    m_dbProgressBar->setMaximumHeight(14);
    m_dbProgressBar->setTextVisible(false);
    m_dbProgressBar->hide();
    m_dbStatusLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_dbProgressBar);
    statusBar()->addPermanentWidget(m_dbStatusLabel);
}

void MainWindow::on_actionAbout_QLocate_triggered()
{
    AboutDialog aboutDlg(this);
    aboutDlg.exec();
}

/*
// Callback che riceve il singolo risultato dal worker/ricerca
void MainWindow::onSearchResultFound(const FileItem &item)
{
    m_pendingResults.append(item);
    // Se il buffer diventa molto grande prima del tick del timer,
    // forziamo uno scarico immediato per non saturare la RAM
    if (m_pendingResults.size() >= m_batchSizeThreshold)
    {
        flushPendingResults();
    }
}
*/

// Scarica il buffer temporaneo nel modello
void MainWindow::flushPendingResults()
{
    if (m_pendingResults.isEmpty())
        return;
    // Passa tutto il blocco al modello
    m_resultsModel->addItems(m_pendingResults);
    // Svuota il buffer per il prossimo ciclo
    m_pendingResults.clear();
}

void MainWindow::on_actionSettings_triggered()
{
    SettingsDialog settingsDialog;
    connect(&settingsDialog, SIGNAL(accepted()), this, SLOT(settingsDialogAccepted()));
    connect(&settingsDialog, SIGNAL(applyClicked()), this, SLOT(settingsDialogAccepted()));
    settingsDialog.exec();
    return;
}

void MainWindow::settingsDialogAccepted()
{
    qDebug() << __PRETTY_FUNCTION__;
    m_maxHistorySize = settings->value("maxHistorySize", 50).toInt();
    m_flushIntervalMillisecs = settings->value("flushIntervalMillisecs", 1000).toInt();
    m_flushTimer->setInterval(m_flushIntervalMillisecs);
    m_batchSizeThreshold = settings->value("batchSizeThreshold", 2000).toInt();
    const bool showToolTips = settings->value("showToolTips", true).toBool();
    ui->actionToolTips->setChecked(showToolTips);
    m_toolTipBlocker->setToolTipsEnabled(showToolTips);
}

QString MainWindow::buildCsvText(QChar separator) const
{
    const bool useFormattedSize = settings->value(QStringLiteral("Export/UseFormattedSize"), true).toBool();
    QAbstractItemModel *model = ui->resultsTableView->model();
    QItemSelectionModel *selection = ui->resultsTableView->selectionModel();
    CsvExporter exporter;
    exporter.setSeparator(separator);
    // Export the selection if there is one, otherwise the whole table
    if (selection != nullptr && selection->hasSelection())
        return exporter.toCsv(model, selection->selectedIndexes(), !useFormattedSize);
    return exporter.toCsv(model, !useFormattedSize);
}

void MainWindow::copyTableToClipboard()
{
    // Tab separator: pastes directly into Excel/LibreOffice cells
    const QString text = buildCsvText(QLatin1Char('\t'));
    QGuiApplication::clipboard()->setText(text);
    ui->statusbar->showMessage("Table copied to the clipboard.");
}

void MainWindow::copyPathsToClipboard()
{
    QAbstractItemModel *model = ui->resultsTableView->model();
    if (model == nullptr || model->rowCount() == 0)
        return;
    // Selection if there is one, otherwise the whole table
    const QList<int> rows = rowsForFileExport();
    CsvExporter exporter;
    const QString text = exporter.toPathList(model, rows, QLatin1Char('\n'));
    // Plain text only: light even with a very large list
    QGuiApplication::clipboard()->setText(text);
    ui->statusbar->showMessage("List of paths copied to the clipboard.");
}

void MainWindow::copyFilesToClipboard()
{
    QAbstractItemModel *model = ui->resultsTableView->model();
    if (model == nullptr || model->rowCount() == 0)
        return;
    const QList<int> rows = rowsForFileExport();
    CsvExporter exporter;
    // URLs only: pasting into a file manager gives the files
    QMimeData *mimeData = new QMimeData();
    mimeData->setUrls(exporter.toUrlList(model, rows));
    // The clipboard takes ownership of mimeData
    QGuiApplication::clipboard()->setMimeData(mimeData);
    ui->statusbar->showMessage("List of files copied to the clipboard.");
}

void MainWindow::exportTableToCsv()
{
    const QString filePath = QFileDialog::getSaveFileName(
            this, tr("Export CSV"),
            exportDirectory() + QLatin1String("/results.csv"),
            tr("CSV files (*.csv);;All files (*)"));
    if (filePath.isEmpty())
        return;
    rememberExportDirectory(filePath);
    CsvExporter exporter;
    QString errorMessage;
    const QString text = buildCsvText(QLatin1Char(';'));
    if (!exporter.saveToFile(text, filePath, &errorMessage))
        QMessageBox::warning(this, tr("Export CSV"), errorMessage);
    else
        ui->statusbar->showMessage("Exported to CSV file.");
}

QList<int> MainWindow::rowsForFileExport() const
{
    QAbstractItemModel *model = ui->resultsTableView->model();
    QItemSelectionModel *selection = ui->resultsTableView->selectionModel();
    if (selection != nullptr && selection->hasSelection())
        return CsvExporter::rowsFromIndexes(selection->selectedIndexes());
    return CsvExporter::allRows(model);
}

QString MainWindow::exportDirectory() const
{
    const QString savedDirectory =
        settings->value(QStringLiteral("Export/lastDirectory")).toString();
    // The saved folder may have been removed or unmounted since last time
    if (!savedDirectory.isEmpty() && QDir(savedDirectory).exists())
        return savedDirectory;
    return QDir::homePath();
}

void MainWindow::rememberExportDirectory(const QString &filePath)
{
    const QString directory = QFileInfo(filePath).absolutePath();
    settings->setValue(QStringLiteral("Export/lastDirectory"), directory);
}

void MainWindow::updateExportActions()
{
    QAbstractItemModel *model = ui->resultsTableView->model();
    const bool hasResults = (model != nullptr && model->rowCount() > 0);
    ui->actionCopy_path_list_to_clipboard->setEnabled(hasResults);
    ui->actionCopy_to_clipboard->setEnabled(hasResults);
    ui->actionCopy_URLs_to_clipboard->setEnabled(hasResults);
    ui->actionExport_to_CSV->setEnabled(hasResults);
    // ui->actionExportTxtNul->setEnabled(hasResults);
    // ui->actionExportCsv->setEnabled(hasResults);
    ui->actionSelect_all->setEnabled(hasResults);
    ui->actionSelect_none->setEnabled(hasResults);
    // Opzionale: abilita "Select none" solo se c'è almeno una riga selezionata
    if (hasResults)
    {
        const QItemSelectionModel *sel = ui->resultsTableView->selectionModel();
        const bool hasSelection = (sel != nullptr && !sel->selectedRows().isEmpty());
        ui->actionSelect_none->setEnabled(hasSelection);
    }
    // const bool bTimerIsEnabled = m_flushTimer->isActive();
    // ui->actionInitialize->setEnabled(!bTimerIsEnabled);
}

void MainWindow::on_actionSelect_all_triggered()
{
    if (ui->resultsTableView->model())
        ui->resultsTableView->selectAll();
    // updateExportActions(); // per aggiornare "Select none"
}

void MainWindow::on_actionSelect_none_triggered()
{
    if (auto *sel = ui->resultsTableView->selectionModel())
        sel->clearSelection();
    // updateExportActions();
}

void MainWindow::installHistoryContextMenu(QComboBox *combo, const QString &historyKey)
{
    ComboHistoryFilter::Callbacks cb;
    cb.saveToHistory = [this, combo, historyKey]
    {
        saveCurrentSearchToCombo(combo, historyKey);
    };
    cb.manageHistory = [this, combo, historyKey]
    {
        editHistory(combo, historyKey);
    };
    combo->installEventFilter(new ComboHistoryFilter(combo, std::move(cb), this));
}

void MainWindow::onToolTipsToggled(bool enabled)
{
    m_toolTipBlocker->setToolTipsEnabled(enabled);
    settings->setValue("showToolTips", enabled);
}

void MainWindow::editHistory(QComboBox *combo, const QString &historyKey)
{
    HistoryEditorDialog dlg("Manage history of " + combo->objectName(),
        settings->value(historyKey).toStringList(), m_maxHistorySize, this);
    dlg.selectItemByText(combo->currentText());
    const int ret = dlg.exec();
    if (ret != QDialog::Accepted && ret != HistoryEditorDialog::SelectRole)
        return;
    const QStringList history = normalizedHistory(dlg.items(), m_maxHistorySize);
    settings->setValue(historyKey, history);
    applyHistoryToCombo(combo, history);
    // Se l'utente ha premuto "Select", usa l'elemento scelto
    // const int row = dlg.selectedRow();
    // if (row >= 0 && row < history.size()) combo->setEditText(history.at(row));
    if (ret == HistoryEditorDialog::SelectRole)
    {
        const QString chosen = dlg.selectedText();
        if (!chosen.isEmpty())
            combo->setEditText(chosen);
    }
}

void MainWindow::applyHistoryToCombo(QComboBox *combo, const QStringList &history)
{
    const QSignalBlocker blocker(combo);
    const QString current = combo->currentText();
    combo->clear();
    combo->addItems(history);
    combo->setEditText(current);
}

void MainWindow::onActionInitializeTriggered()
{
    qDebug() << __PRETTY_FUNCTION__;
    // ui->btnStop->click();
    // m_flushTimer->stop();
    stopSearch();
    m_pendingResults.clear();
    m_resultsModel->clear();
    m_lastTotalResults = 0;
    m_lastElapsedTimeMs = 0;
    ui->checkBoxCase->setChecked(false);
    ui->checkBoxOnlyBasename->setChecked(false);
    ui->checkInvertPathFilter->setChecked(false);
    ui->chkFilterName->setChecked(true);
    ui->chkFilterPath->setChecked(true);
    ui->comboSearch->setEditText("");
    ui->comboGrepFilter->setEditText("");
    ui->comboTableFilter->setEditText("");
    ui->comboSizeCondition->setCurrentIndex(0);
    ui->radioAll->setChecked(true);
    m_proxyModel->setResultType(static_cast<SearchResultsModel::ResultType>(0));
    // ui->comboSizeUnit->setCurrentIndex(0);
    ui->comboSearch->setFocus();
    ui->statusbar->showMessage(tr("Initialized, ready"));
    setWindowTitle(qAppName());
}

void MainWindow::fetchLastDbUpdateFromSystemd()
{
    const QString serviceName = "org.freedesktop.systemd1";
    const QString propsInterface = "org.freedesktop.DBus.Properties";
    QDBusConnection systemBus = QDBusConnection::systemBus();
    // 1. Prova prima dall'ultima esecuzione del servizio (funziona sia per aggiornamenti manuali che automatici)
    QDBusInterface serviceIface(serviceName,
        "/org/freedesktop/systemd1/unit/plocate_2dupdatedb_2eservice",
        propsInterface,
        systemBus);
    if (serviceIface.isValid())
    {
        QDBusReply<QVariant> reply = serviceIface.call("Get", "org.freedesktop.systemd1.Service", "ExecMainExitTimestamp");
        if (reply.isValid())
        {
            quint64 usec = reply.value().toULongLong();
            if (usec > 0)
            {
                m_lastDbUpdate = QDateTime::fromMSecsSinceEpoch(usec / 1000);
                return;
            }
        }
    }
    // 2. Fallback dopo un riavvio del PC: legge l'ultimo scatto persistente del timer
    QDBusInterface timerIface(serviceName,
        "/org/freedesktop/systemd1/unit/plocate_2dupdatedb_2etimer",
        propsInterface,
        systemBus);
    if (timerIface.isValid())
    {
        QDBusReply<QVariant> reply = timerIface.call("Get", "org.freedesktop.systemd1.Timer", "LastTriggerUSec");
        if (reply.isValid())
        {
            quint64 usec = reply.value().toULongLong();
            if (usec > 0)
            {
                m_lastDbUpdate = QDateTime::fromMSecsSinceEpoch(usec / 1000);
            }
        }
    }
}

void MainWindow::setupSystemdMonitor()
{
    const QString unitPath = "/org/freedesktop/systemd1/unit/plocate_2dupdatedb_2eservice";
    const QString serviceName = "org.freedesktop.systemd1";
    const QString propsInterface = "org.freedesktop.DBus.Properties";
    QDBusConnection systemBus = QDBusConnection::systemBus();
    // systemd emits unit signals only if at least one client has subscribed
    // QDBusInterface managerIface(serviceName,
    // "/org/freedesktop/systemd1",
    // "org.freedesktop.systemd1.Manager",
    // systemBus);
    if (systemBus.isConnected())
    {
        QDBusInterface managerIface(serviceName,
            QStringLiteral("/org/freedesktop/systemd1"),
            QStringLiteral("org.freedesktop.systemd1.Manager"),
            systemBus);
        if (managerIface.isValid())
        {
            QDBusReply<void> subReply = managerIface.call(QStringLiteral("Subscribe"));
            if (subReply.isValid())
            {
                m_systemdSubscribed = true;
            }
            else if (subReply.error().name() != QStringLiteral("org.freedesktop.systemd1.AlreadySubscribed"))
            {
                qWarning() << "systemd Subscribe failed:" << subReply.error().message();
            }
        }
    }
    //managerIface.call("Subscribe");
    // Listen for state changes before reading the current state, so none is missed
    systemBus.connect(serviceName,
        unitPath,
        propsInterface,
        "PropertiesChanged",
        this,
        SLOT(onSystemdPropertiesChanged(QString, QVariantMap, QStringList)));
    // Read the last update time
    fetchLastDbUpdateFromSystemd();
    // Check whether the service is already running
    bool isRunning = false;
    QDBusInterface unitIface(serviceName, unitPath, propsInterface, systemBus);
    if (unitIface.isValid())
    {
        QDBusReply<QVariant> reply = unitIface.call("Get", "org.freedesktop.systemd1.Unit", "ActiveState");
        if (reply.isValid())
        {
            const QString state = reply.value().toString();
            isRunning = (state == "activating" || state == "active");
        }
    }
    // Always call it, so the status label is filled at startup too
    setUpdatingState(isRunning);
}
/*
void MainWindow::setupSystemdMonitor()
{
    const QString unitPath = "/org/freedesktop/systemd1/unit/plocate_2dupdatedb_2eservice";
    const QString serviceName = "org.freedesktop.systemd1";
    const QString propsInterface = "org.freedesktop.DBus.Properties";
    QDBusConnection systemBus = QDBusConnection::systemBus();
    // Legge l'ultimo aggiornamento e verifica se è già in esecuzione
    fetchLastDbUpdateFromSystemd();
    QDBusInterface iface(serviceName, unitPath, propsInterface, systemBus);
    if (iface.isValid())
    {
        QDBusReply<QVariant> reply = iface.call("Get", "org.freedesktop.systemd1.Unit", "ActiveState");
        if (reply.isValid())
        {
            QString state = reply.value().toString();
            setUpdatingState(state == "activating" || state == "active");
        }
    }
    systemBus.connect(serviceName,
        unitPath,
        propsInterface,
        "PropertiesChanged",
        this,
        SLOT(onSystemdPropertiesChanged(QString, QVariantMap, QStringList)));
}
*/
void MainWindow::setUpdatingState(bool isUpdating)
{
    ui->actionUpdate_database->setEnabled(!isUpdating);
    if (isUpdating)
    {
        m_dbProgressBar->show();
        m_dbStatusLabel->setText(tr("Updating index..."));
        m_dbStatusLabel->setToolTip(tr("updatedb is currently running in the background"));
    }
    else
    {
        m_dbProgressBar->hide();
        fetchLastDbUpdateFromSystemd();
        updateDbTimestamp();
    }
}

void MainWindow::updateDbTimestamp()
{
    if (m_dbAgeTimer && m_dbAgeTimer->isActive())
    {
        m_dbAgeTimer->start();
    }
    if (!m_lastDbUpdate.isValid())
    {
        m_dbStatusLabel->setText(tr("Indexed: never"));
        return;
    }
    qint64 secsAgo = m_lastDbUpdate.secsTo(QDateTime::currentDateTime());
    QString ageText;
    if (secsAgo < 60)
    {
        ageText = tr("just now");
    }
    else if (secsAgo < 3600)
    {
        ageText = tr("%1 min ago").arg(secsAgo / 60);
    }
    else if (secsAgo < 86400)
    {
        const qint64 hours = secsAgo / 3600;
        const qint64 minutes = (secsAgo % 3600) / 60;
        if (hours == 1)
            ageText = minutes > 0
                ? tr("1 hour %1 min ago").arg(minutes)
                : tr("1 hour ago");
        else
            ageText = minutes > 0
                ? tr("%1 hours %2 min ago").arg(hours).arg(minutes)
                : tr("%1 hours ago").arg(hours);
    }
    else if (secsAgo < 7 * 86400) // entro una settimana
    {
        const qint64 days = secsAgo / 86400;
        const qint64 hours = (secsAgo % 86400) / 3600;
        if (days == 1)
            ageText = hours > 0
                ? tr("1 day %1 h ago").arg(hours)
                : tr("1 day ago");
        else
            ageText = hours > 0
                ? tr("%1 days %2 h ago").arg(days).arg(hours)
                : tr("%1 days ago").arg(days);
    }
    else
    {
        ageText = m_lastDbUpdate.toString("dd/MM HH:mm");
    }
    m_dbStatusLabel->setText(tr("Indexed: %1 (%2)")
        .arg(m_lastDbUpdate.toString("HH:mm"), ageText));
    m_dbStatusLabel->setToolTip(tr("Last plocate database update: %1")
        .arg(m_lastDbUpdate.toString("dddd dd/MM/yyyy HH:mm:ss")));
}

void MainWindow::onSystemdPropertiesChanged(const QString &interfaceName,
    const QVariantMap &changedProperties,
    const QStringList &invalidatedProperties)
{
    Q_UNUSED(interfaceName);
    Q_UNUSED(invalidatedProperties);
    if (changedProperties.contains("ActiveState"))
    {
        QString state = changedProperties.value("ActiveState").toString();
        bool isRunning = (state == "activating" || state == "active");
        setUpdatingState(isRunning);
    }
}

void MainWindow::onHeaderContextMenu(const QPoint &pos)
{
    if (m_header == nullptr) return;
    QMenu menu(m_header);
    QAction *action = menu.addAction(tr("Autoresize all culumns"));
    connect(action, SIGNAL(triggered()), this, SLOT(onAutoResizeAllColumns()));
    menu.exec(m_header->viewport()->mapToGlobal(pos));
}

void MainWindow::onAutoResizeAllColumns()
{
    ui->resultsTableView->resizeColumnsToContents();
}