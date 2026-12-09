// HistoryEditorDialog.h
#pragma once
#include <QDialog>
#include <QStringList>
#include <QSettings>

namespace Ui { class HistoryEditorDialog; }

class HistoryEditorDialog : public QDialog
{
    Q_OBJECT
public:
    explicit HistoryEditorDialog(const QString &title,
        const QStringList &items,
        QWidget *parent = nullptr);
    ~HistoryEditorDialog() override;

    QStringList items() const;

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
private:
    Ui::HistoryEditorDialog *ui;
    void loadDialogGeometry();
    void saveDialogGeometry();
    QSettings m_settings; // o passa il puntatore a settings della MainWindow
private slots:
    void addItem();
    void editCurrent();
    void removeCurrent();
    void moveUp();
    void moveDown();
    void moveTop();
    void moveBottom();
    void refreshButtons();
};