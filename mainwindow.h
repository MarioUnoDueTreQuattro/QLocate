#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QButtonGroup>
#include <QSettings>
#include <QComboBox>
#include <QTimer>
#include <QElapsedTimer>
#include <QVector>
#include <KFileItemActions>
#include "searchresultsproxymodel.h"
#include "searchresultsmodel.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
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
    void onSearchResultFound(const FileItem &item);

    // Slot chiamato dal timer per scaricare il buffer nel modello
    void flushPendingResults();

    // Slot chiamato quando la ricerca finisce
    //void onSearchFinished();
    // Slot legate all'interfaccia utente
    void onSearchRequested();
    // Slot legate ai segnali di LocateRunner
    void onResultFound(const QString &filePath);
    void onSearchFinished(int totalResults, qint64 elapsedTimeMs);
    void onErrorOccurred(const QString &errorMessage);
    void onSearchStateChanged(bool isRunning);
    void on_actionExit_triggered();
    void on_actionAbout_Qt_triggered();
    void on_actionUpdate_database_triggered();
    void checkBoxOnlyBasenameChanged();
    void on_actionAbout_QLocate_triggered();
    void on_actionSettings_triggered();
private:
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
    //SearchProxyModel *m_proxyModel{nullptr};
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
    const int MAX_SEARCH_HISTORY_SIZE = 25;
    QTimer *m_flushTimer;
    QElapsedTimer m_searchTimer;
    QVector<FileItem> m_pendingResults;
    static constexpr int FLUSH_INTERVAL_MS = 1000; // Ogni quanto aggiornare la GUI (es. 250 ms)
    static constexpr int BATCH_SIZE_THRESHOLD = 2000; // O forza il flush se accumula X elementi
    QString buildCsvText(QChar separator) const;
    QList<int> rowsForFileExport() const;
    QString exportDirectory() const;
    void rememberExportDirectory(const QString &filePath);
    void installHistoryContextMenu(QComboBox *combo, const QString &historyKey);
private slots:
    void updateExportActions();
    void settingsDialogAccepted();
    void copyTableToClipboard();
    void copyPathsToClipboard();   // text only
    void copyFilesToClipboard();   // file URLs only
    void exportTableToCsv();
    void on_actionSelect_all_triggered();
    void on_actionSelect_none_triggered();
    void editHistory(QComboBox *combo, const QString &historyKey);
    void applyHistoryToCombo(QComboBox *combo, const QStringList &history);
    void onSearchModeChanged(int modeId);
    void onActionInitializeTriggered();
};

#endif // MAINWINDOW_H