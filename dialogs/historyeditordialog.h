#pragma once
#include <QDialog>
#include <QStringList>
#include <QSettings>

namespace Ui { class HistoryEditorDialog; }

class HistoryEditorDialog : public QDialog
{
    Q_OBJECT
public:
    enum Result
    {
        SelectRole = QDialog::Accepted + 1
    };
    explicit HistoryEditorDialog(const QString &title, const QStringList &items, int maxItems, QWidget *parent = nullptr);
    ~HistoryEditorDialog() override;
    QStringList items() const;
    int selectedRow() const;
    QString selectedText() const;
    void selectItemByText(const QString &text);
protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
private:
    Ui::HistoryEditorDialog *ui;
    void loadDialogGeometry();
    void saveDialogGeometry();
    QSettings m_settings;
    int m_maxHistorySize;
    void addItemFromText(const QString &text);
private slots:
    void selectCurrent();
    void addItem();
    void editCurrent();
    void removeCurrent();
    void moveUp();
    void moveDown();
    void moveTop();
    void moveBottom();
    void refreshButtons();
};