#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSettings>
#include <QComboBox>
#include "searchresultsproxymodel.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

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
void checkBoxOnlyFileChanged();
void on_actionAbout_QLocate_triggered();

private:
    void setupTableView();
    void setupConnections();
    void loadSettings();
    void saveSettings();
    void onTableViewContextMenuRequested(const QPoint &pos);
    void onActionCopyFilenameTriggered();
    void onActionCopyPathTriggered();
    void onActionCopyFullPathTriggered();
    void onActionDeleteRowTriggered();
    void onActionShowInFileManagerTriggered();
    Ui::MainWindow *ui;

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
        const int MAX_SEARCH_HISTORY_SIZE=25;
};

#endif // MAINWINDOW_H