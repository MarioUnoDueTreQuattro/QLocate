// HistoryEditorDialog.cpp
#include "historyeditordialog.h"
#include "ui_historyeditordialog.h"
#include <QCloseEvent>
#include <QInputDialog>

namespace
{
constexpr QLatin1String kGeometryGroup("HistoryEditorDialog");
}

HistoryEditorDialog::HistoryEditorDialog(const QString &title,
    const QStringList &items,
    QWidget *parent)
    : QDialog(parent), ui(new Ui::HistoryEditorDialog)
{
    ui->setupUi(this);
    setWindowTitle(title);
    ui->listHistory->addItems(items);
    connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(ui->btnEdit, &QPushButton::clicked, this, &HistoryEditorDialog::editCurrent);
    connect(ui->btnRemove, &QPushButton::clicked, this, &HistoryEditorDialog::removeCurrent);
    connect(ui->btnUp, &QPushButton::clicked, this, &HistoryEditorDialog::moveUp);
    connect(ui->btnDown, &QPushButton::clicked, this, &HistoryEditorDialog::moveDown);
    connect(ui->listHistory, &QListWidget::itemDoubleClicked,
        this, &HistoryEditorDialog::editCurrent);
    connect(ui->listHistory, &QListWidget::currentRowChanged,
        this, &HistoryEditorDialog::refreshButtons);
    connect(this, &QDialog::finished, this, [this](int)
    {
        saveDialogGeometry();
    });
    if (ui->listHistory->count() > 0)
        ui->listHistory->setCurrentRow(0);
    refreshButtons();
    loadDialogGeometry();
}

HistoryEditorDialog::~HistoryEditorDialog() { delete ui; }

QStringList HistoryEditorDialog::items() const
{
    QStringList out;
    out.reserve(ui->listHistory->count());
    for (int i = 0; i < ui->listHistory->count(); ++i)
        out.append(ui->listHistory->item(i)->text());
    return out;
}

void HistoryEditorDialog::editCurrent()
{
    auto *item = ui->listHistory->currentItem();
    if (!item) return;
    bool ok = false;
    const QString newText = QInputDialog::getText(
            this, tr("Edit item"), tr("New value:"),
            QLineEdit::Normal, item->text(), &ok)
        .trimmed();
    if (ok && !newText.isEmpty()) item->setText(newText);
}

void HistoryEditorDialog::removeCurrent()
{
    delete ui->listHistory->takeItem(ui->listHistory->currentRow());
    refreshButtons();
}

void HistoryEditorDialog::moveUp()
{
    const int row = ui->listHistory->currentRow();
    if (row <= 0) return;
    auto *item = ui->listHistory->takeItem(row);
    ui->listHistory->insertItem(row - 1, item);
    ui->listHistory->setCurrentRow(row - 1);
}

void HistoryEditorDialog::moveDown()
{
    const int row = ui->listHistory->currentRow();
    if (row < 0 || row >= ui->listHistory->count() - 1) return;
    auto *item = ui->listHistory->takeItem(row);
    ui->listHistory->insertItem(row + 1, item);
    ui->listHistory->setCurrentRow(row + 1);
}

void HistoryEditorDialog::refreshButtons()
{
    const int row = ui->listHistory->currentRow();
    const bool hasSel = (row >= 0);
    ui->btnEdit->setEnabled(hasSel);
    ui->btnRemove->setEnabled(hasSel);
    ui->btnUp->setEnabled(hasSel && row > 0);
    ui->btnDown->setEnabled(hasSel && row < ui->listHistory->count() - 1);
}

void HistoryEditorDialog::loadDialogGeometry()
{
    m_settings.beginGroup(kGeometryGroup);
    const QByteArray geom = m_settings.value("geometry").toByteArray();
    m_settings.endGroup();
    if (!geom.isEmpty()) restoreGeometry(geom);
    else resize(520, 400); // default sensato
}

void HistoryEditorDialog::saveDialogGeometry()
{
    m_settings.beginGroup(kGeometryGroup);
    m_settings.setValue("geometry", saveGeometry());
    m_settings.endGroup();
}

void HistoryEditorDialog::closeEvent(QCloseEvent *event)
{
    //saveDialogGeometry();
    QDialog::closeEvent(event);
}