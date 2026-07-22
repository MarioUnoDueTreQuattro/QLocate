#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

// Forward declarations per velocizzare i tempi di compilazione
class SearchResultsModel;
class SearchProxyModel;
class FileItemDelegate;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    // Override dell'evento di chiusura per salvare lo stato dell'interfaccia
    void closeEvent(QCloseEvent *event) override;

private:
    // Metodi di configurazione interna
    void setupTableView();
    void loadSettings();
    void saveSettings();

    // Puntatore alla UI generata da Qt Designer
    Ui::MainWindow *ui;

    // Modelli e componenti della tabella
    SearchResultsModel *m_resultsModel{nullptr};
    SearchProxyModel   *m_proxyModel{nullptr};
    FileItemDelegate   *m_delegate{nullptr};
};

#endif // MAINWINDOW_H