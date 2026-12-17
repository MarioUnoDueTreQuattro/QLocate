#pragma once
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDebug>
#include <QLineEdit>
#include <QMenu>
#include <QObject>
#include <functional>
#include <memory>

class ComboHistoryFilter : public QObject
{
    Q_OBJECT
public:
    // Azioni callback
    struct Callbacks
    {
        std::function<void()> saveToHistory; // "Salva in cronologia"
        std::function<void()> manageHistory; // "Gestisci cronologia…"
    };

    ComboHistoryFilter(QComboBox *combo, Callbacks cb, QObject *parent = nullptr)
        : QObject(parent), m_combo(combo), m_cb(std::move(cb))
    {
    }

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (ev->type() == QEvent::ContextMenu && obj == m_combo)
        {
            auto *ce = static_cast<QContextMenuEvent *>(ev);
            showMenu(ce->globalPos());
            ev->accept();
            return true;
        }
        return QObject::eventFilter(obj, ev);
    }

private:
    void showMenu(const QPoint &globalPos)
    {
        QMenu *menu = nullptr;
        bool owned = false;
        if (QLineEdit *le = m_combo->lineEdit())
        {
            menu = le->createStandardContextMenu();
            owned = true; // siamo responsabili della distruzione
        }
        else
        {
            menu = new QMenu(m_combo);
            owned = true;
        }
        // Aggiungi le voci custom AL menu standard (non a un menu separato)
        menu->addSeparator();
        QAction *saveAct = menu->addAction(tr("Save in history"));
        QAction *manageAct = menu->addAction(tr("Manage history…"));
        saveAct->setIcon(QIcon::fromTheme("document-save"));
        QIcon historyIcon = QIcon::fromTheme("view-history");
        if (historyIcon.isNull())
        {
            historyIcon = QIcon::fromTheme("edit-undo-history"); // fallback
        }
        manageAct->setIcon(historyIcon);
        const QString text = m_combo->currentText().trimmed();
        saveAct->setEnabled(text.length() >= 3);
        QAction *chosen = menu->exec(globalPos);
        if (chosen == saveAct && m_cb.saveToHistory)
            m_cb.saveToHistory();
        else if (chosen == manageAct && m_cb.manageHistory)
            m_cb.manageHistory();
        delete menu; // pulizia
    }
    QComboBox *m_combo;
    Callbacks m_cb;
};