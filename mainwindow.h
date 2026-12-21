#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "searchresultsmodel.h"
#include "searchresultsproxymodel.h"
#include <KFileItemActions>
#include <QButtonGroup>
#include <QComboBox>
#include <QDateTime>
#include <QElapsedTimer>
#include <QHeaderView>
#include <QLabel>
#include <QMainWindow>
#include <QProcess>
#include <QProgressBar>
#include <QSettings>
#include <QTimer>
#include <QVariantMap>
#include <QVector>

QT_BEGIN_NAMESPACE
namespace Ui
{
class MainWindow;
}
QT_END_NAMESPACE

enum SearchMode
{
    ModeAll = 0,
    ModeFilesOnly = 1,
    ModeDirsOnly = 2
};

// Forward declarations per velocizzare la compilazione
class SearchResultsModel;
class FileItemDelegate;
class LocateRunner;
class ToolTipBlocker;
class FileMetadataWorker;
class QThread;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    // Slot collegato al segnale 'resultFound' del tuo motore di ricerca
    //void onSearchResultFound(const FileItem &item);
    // Slot chiamato dal timer per scaricare il buffer nel modello
    void flushPendingResults();
    // Slot chiamato quando la ricerca finisce
    // void onSearchFinished();
    // Slot legate all'interfaccia utente
    void onSearchRequested();
    // Slot legate ai segnali di LocateRunner
    //void onResultFound(const QString &filePath);
    //void onSearchFinished(int totalResults, qint64 elapsedTimeMs);
    void onErrorOccurred(const QString &errorMessage);
    //void onSearchStateChanged(bool isRunning);
    void on_actionExit_triggered();
    void on_actionAbout_Qt_triggered();
    void on_actionUpdate_database_triggered();
    void onUpdateDatabaseFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onUpdateDatabaseError(QProcess::ProcessError error);
    void checkBoxOnlyBasenameChanged();
    void on_actionAbout_QLocate_triggered();
    void on_actionSettings_triggered();
private:
    void setupWorker();
    void setSearchingUi(bool searching);
    void endSearch();
    void abortSearch();
    int m_savedSortColumn{-1};
    Qt::SortOrder m_savedSortOrder{Qt::AscendingOrder};
    QThread *m_workerThread{nullptr};
    FileMetadataWorker *m_metadataWorker{nullptr};
    quint64 m_currentSearchId{0};
    void cleanupUpdateProcess();
    QProcess *m_updateProcess = nullptr;
    ToolTipBlocker *m_toolTipBlocker = nullptr;
    //QHash<QString, QString> m_typeCache;
    QHeaderView *m_header;
    QLabel *m_dbStatusLabel;
    QProgressBar *m_dbProgressBar;
    bool m_systemdSubscribed = false;
    void setupSystemdMonitor();
    void setUpdatingState(bool isUpdating);
    void updateDbTimestamp();
    QDateTime m_lastDbUpdate;
    void fetchLastDbUpdateFromSystemd();
    void setupTableView();
    void setupConnections();
    void loadSettings();
    void saveSettings();
    void onTableViewContextMenuRequested(const QPoint &pos);
    void onActionCopyFilenameTriggered();
    void onActionCopyPathTriggered();
    void onActionCopyFullPathTriggered();
    // void onActionDeleteRowTriggered();
    void deleteSelectedRows(bool moveToTrash);
    void onActionShowInFileManagerTriggered();
    Ui::MainWindow *ui;
    KFileItemActions *m_kioActions = nullptr;
    QButtonGroup *m_modeGroup;
    // Componenti della vista e del modello
    SearchResultsModel *m_resultsModel{nullptr};
    SearchResultsProxyModel *m_proxyModel;
    // SearchProxyModel *m_proxyModel{nullptr};
    FileItemDelegate *m_delegate{nullptr};
    // Motore di ricerca asincrono
    LocateRunner *m_locateRunner{nullptr};
    QSettings *settings;
    void onFilterColumnsChanged();
    void updateStatusBar();
    qint64 m_lastElapsedTimeMs{0};
    int m_lastTotalResults{0};
    void clearSearchText();
    void clearFilterText();
    void clearGrepText();
    void updateSizeFilter();
    void setupWidgets();
    void saveCurrentSearchToCombo(QComboBox *combo, const QString &historyKey);
    int m_maxHistorySize = 50;
    QTimer *m_flushTimer;
    QTimer *m_dbAgeTimer;
    QElapsedTimer m_searchTimer;
    QVector<FileItem> m_pendingResults;
    int m_flushIntervalMillisecs = 1000; // Ogni quanto aggiornare la GUI (es. 250 ms)
    int m_batchSizeThreshold = 2000; // O forza il flush se accumula X elementi
    QString buildCsvText(QChar separator) const;
    QList<int> rowsForFileExport() const;
    QString exportDirectory() const;
    void rememberExportDirectory(const QString &filePath);
    void installHistoryContextMenu(QComboBox *combo, const QString &historyKey);
private slots:
    void onBatchReady(quint64 searchId, const QVector<FileItem> &items);
    void onWorkerSearchFinished(quint64 searchId, int totalResults);
    void stopSearch();
    void onToolTipsToggled(bool enabled);
    void onHeaderContextMenu(const QPoint &pos);
    void onAutoResizeAllColumns();
    void onSystemdPropertiesChanged(const QString &interfaceName,
        const QVariantMap &changedProperties,
        const QStringList &invalidatedProperties);
    void updateExportActions();
    void settingsDialogAccepted();
    void copyTableToClipboard();
    void copyPathsToClipboard(); // text only
    void copyFilesToClipboard(); // file URLs only
    void exportTableToCsv();
    void on_actionSelect_all_triggered();
    void on_actionSelect_none_triggered();
    void editHistory(QComboBox *combo, const QString &historyKey);
    void applyHistoryToCombo(QComboBox *combo, const QStringList &history);
    void onSearchModeChanged(int modeId);
    void onActionInitializeTriggered();
};

#endif // MAINWINDOW_H