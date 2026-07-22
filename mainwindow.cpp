#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "columnindex.h"
#include "fileitemdelegate.h"
#include "searchproxymodel.h"
#include "searchresultsmodel.h"

#include <QCloseEvent>
#include <QHeaderView>
#include <QSettings>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_resultsModel(new SearchResultsModel(this))
    , m_proxyModel(new SearchProxyModel(this))
    , m_delegate(new FileItemDelegate(this))
{
    ui->setupUi(this);

    setupTableView();
    loadSettings();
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
    // Collegamento della catena Model -> Proxy -> View
    m_proxyModel->setSourceModel(m_resultsModel);
    ui->resultsTableView->setModel(m_proxyModel);

    // Assegnazione del delegate personalizzato
    ui->resultsTableView->setItemDelegate(m_delegate);

    // Abilita l'ordinamento cliccando sulle colonne
    ui->resultsTableView->setSortingEnabled(true);

    // Impostazione delle larghezze predefinite basate su ColumnIndex
    for (int i = 0; i < ColumnIndex::ColumnCount; ++i) {
        ui->resultsTableView->setColumnWidth(i, ColumnIndex::defaultWidth(i));
    }
}

void MainWindow::loadSettings()
{
    QSettings settings;

    if (settings.contains("Geometry")) {
        restoreGeometry(settings.value("Geometry").toByteArray());
    }
    if (settings.contains("WindowState")) {
        restoreState(settings.value("WindowState").toByteArray());
    }

    QHeaderView *header = ui->resultsTableView->horizontalHeader();
    if (header && settings.contains("ColumnState")) {
        header->restoreState(settings.value("ColumnState").toByteArray());
    }
}

void MainWindow::saveSettings()
{
    QSettings settings;

    settings.setValue("Geometry", saveGeometry());
    settings.setValue("WindowState", saveState());

    QHeaderView *header = ui->resultsTableView->horizontalHeader();
    if (header) {
        settings.setValue("ColumnState", header->saveState());
    }
}