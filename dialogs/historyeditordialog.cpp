#include "historyeditordialog.h"
#include "ui_historyeditordialog.h"
#include <QCloseEvent>
#include <QInputDialog>
#include <QMessageBox>

namespace
{
constexpr QLatin1String kGeometryGroup("HistoryEditorDialog");
}

HistoryEditorDialog::HistoryEditorDialog(const QString &title,
    const QStringList &items, int maxItems,
    QWidget *parent)
    : QDialog(parent), ui(new Ui::HistoryEditorDialog)
{
    ui->setupUi(this);
    setWindowTitle(title);
    m_maxHistorySize = maxItems;
    ui->listHistory->setDragDropMode(QAbstractItemView::InternalMove);
    ui->listHistory->viewport()->installEventFilter(this);
    ui->listHistory->addItems(items);
    connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(ui->btnEdit, &QPushButton::clicked, this, &HistoryEditorDialog::editCurrent);
    connect(ui->btnRemove, &QPushButton::clicked, this, &HistoryEditorDialog::removeCurrent);
    connect(ui->btnUp, &QPushButton::clicked, this, &HistoryEditorDialog::moveUp);
    connect(ui->btnDown, &QPushButton::clicked, this, &HistoryEditorDialog::moveDown);
    connect(ui->btnAdd, &QPushButton::clicked, this, &HistoryEditorDialog::addItem);
    connect(ui->btnTop, &QPushButton::clicked, this, &HistoryEditorDialog::moveTop);
    connect(ui->btnBottom, &QPushButton::clicked, this, &HistoryEditorDialog::moveBottom);
    connect(ui->listHistory, &QListWidget::itemDoubleClicked, this, &HistoryEditorDialog::editCurrent);
    connect(ui->listHistory, &QListWidget::currentRowChanged, this, &HistoryEditorDialog::refreshButtons);
    connect(ui->listHistory->model(), &QAbstractItemModel::rowsMoved, this, &HistoryEditorDialog::refreshButtons);
    connect(this, &QDialog::finished, this, [this](int)
    { saveDialogGeometry(); });
    if (ui->listHistory->count() > 0) ui->listHistory->setCurrentRow(0);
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
    const QString newText = QInputDialog::getText(this, tr("Edit item"), tr("New value:"), QLineEdit::Normal, item->text(), &ok).trimmed();
    if (!ok || newText.isEmpty()) return;
    // Dedup: il nuovo testo coincide con un ALTRO elemento?
    for (int i = 0; i < ui->listHistory->count(); ++i)
    {
        auto *other = ui->listHistory->item(i);
        if (other == item) continue;
        if (other->text().compare(newText, Qt::CaseInsensitive) == 0)
        {
            QMessageBox::information(this, tr("Duplicate"), tr("The value \"%1\" is already in the list.").arg(newText));
            return;
        }
    }
    item->setText(newText);
}
/*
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
*/

void HistoryEditorDialog::removeCurrent()
{
    delete ui->listHistory->takeItem(ui->listHistory->currentRow());
    refreshButtons();
}

void HistoryEditorDialog::addItem()
{
    if (m_maxHistorySize > 0 && ui->listHistory->count() >= m_maxHistorySize)
    {
        QMessageBox::information(this, tr("Limit reached"),
            tr("The list can contain at most %1 items.\nLimit can be configured in settings dialog.").arg(m_maxHistorySize));
        return;
    }
    bool ok = false;
    const QString text = QInputDialog::getText(
            this, tr("Add item"), tr("New value:"),
            QLineEdit::Normal, QString(), &ok)
        .trimmed();
    if (!ok || text.isEmpty()) return;
    auto *item = new QListWidgetItem(text);
    const int row = ui->listHistory->currentRow();
    // Inserisce dopo l'elemento corrente, oppure in coda se nulla è selezionato
    const int insertRow = (row >= 0) ? row + 1 : ui->listHistory->count();
    ui->listHistory->insertItem(insertRow, item);
    ui->listHistory->setCurrentRow(insertRow);
    refreshButtons();
}

void HistoryEditorDialog::moveTop()
{
    const int row = ui->listHistory->currentRow();
    if (row <= 0) return;
    auto *item = ui->listHistory->takeItem(row);
    ui->listHistory->insertItem(0, item);
    ui->listHistory->setCurrentRow(0);
}

void HistoryEditorDialog::moveBottom()
{
    const int row = ui->listHistory->currentRow();
    if (row < 0 || row >= ui->listHistory->count() - 1) return;
    auto *item = ui->listHistory->takeItem(row);
    ui->listHistory->insertItem(ui->listHistory->count(), item);
    ui->listHistory->setCurrentRow(ui->listHistory->count() - 1);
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
    const int count = ui->listHistory->count();
    const bool hasSel = (row >= 0);
    ui->btnEdit->setEnabled(hasSel);
    ui->btnRemove->setEnabled(hasSel);
    ui->btnUp->setEnabled(hasSel && row > 0);
    ui->btnDown->setEnabled(hasSel && row < ui->listHistory->count() - 1);
    ui->btnTop->setEnabled(hasSel && row > 0);
    ui->btnBottom->setEnabled(hasSel && row < count - 1);
    ui->labelItemsCount->setText(QString("History items count: %1").arg(items().size()));
}

void HistoryEditorDialog::loadDialogGeometry()
{
    m_settings.beginGroup(kGeometryGroup);
    const QByteArray geom = m_settings.value("geometry").toByteArray();
    m_settings.endGroup();
    if (!geom.isEmpty())
        restoreGeometry(geom);
    else
        resize(520, 400); // default sensato
}

void HistoryEditorDialog::saveDialogGeometry()
{
    m_settings.beginGroup(kGeometryGroup);
    m_settings.setValue("geometry", saveGeometry());
    m_settings.endGroup();
}

void HistoryEditorDialog::closeEvent(QCloseEvent *event)
{
    // saveDialogGeometry();
    QDialog::closeEvent(event);
}

bool HistoryEditorDialog::eventFilter(QObject *obj, QEvent *event)
{
    if (obj == ui->listHistory->viewport() && event->type() == QEvent::MouseButtonDblClick)
    {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        // Determina se il doppio clic è avvenuto su un elemento
        QListWidgetItem *item = ui->listHistory->itemAt(mouseEvent->pos());
        if (!item)
        {
            addItem();
            return true; // L'evento è stato gestito, interrompi la propagazione
        }
        // Se c'è un elemento, lascia che itemDoubleClicked gestisca normalmente la modifica
    }
    return QDialog::eventFilter(obj, event);
}